#include "flight.h"
#include <algorithm>
#include <cstdlib>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto read_flight_parameters(bytes data)->flight_parameters {
  binary_reader f{data, "flight parameters"};
  flight_parameters p;
  for(auto q : {&p.pitch_cap, &p.roll_cap, &p.yaw_cap, &p.pitch_command_cap, &p.turn_command_cap,
                &p.airspeed_closing, &p.retained}) {
    *q = f.integer<int16_t>();
  }
  for(auto q :
      {&p.ceiling_slope, &p.angular_damping, &p.pitch_level_shift, &p.roll_level_shift, &p.bank_heading_shift,
       &p.max_altitude, &p.idle_altitude, &p.max_speed, &p.idle_speed, &p.drag}) {
    *q = f.integer<int32_t>();
  }
  f.require_end();
  if(p.max_speed == p.idle_speed) {
    f.fail("zero speed span");
  }
  p.ceiling_slope =
      wrap_long((int64_t(p.max_altitude) - p.idle_altitude) * 65536 / (p.max_speed - p.idle_speed));
  return p;
}
namespace {
auto clamp(int v, int cap)->int16_t {
  return int16_t(std::clamp(v, -cap, cap));
}
auto absolute(int v)->int {
  return std::min(32767, std::abs(int(wrap_word(v))));
}
auto approach_long(int32_t value, int32_t target, int32_t step)->int32_t {
  if(target < value) {
    return std::max(target, wrap_long(int64_t(value) - step));
  }
  if(target > value) {
    return std::min(target, wrap_long(int64_t(value) + step));
  }
  return value;
}
} // anonymous namespace
flight_controller::flight_controller(flight_parameters const &parameters, vec3<int16_t> const &angles,
                                     vec3<int32_t> const &position, int32_t speed, int16_t throttle)
    : p{parameters} {
  s.body = {0, speed, 0};
  s.throttle = throttle;
  s.angles = angles;
  s.position = position;
  // The original constructs this cache before assigning the mission pose.
  // The first control tick replaces its identity transform.
  s.inverse = {};
}
void flight_controller::control(std::array<int32_t, 4> const &axes, std::array<bool, 4> const &damage,
                                int16_t delta, bool lever, int32_t ground) {
  int pitch = s.angles[0];
  int roll = s.angles[1];
  if(lever) {
    s.throttle = clamp(wrap_word(int64_t(axes[3]) * 8), 1024);
  } else {
    auto change = wrap_word(fixed_multiply(100, axes[3], 8));
    if(change) {
      s.throttle = clamp(wrap_word(int(s.throttle) + integrate(change, delta)), 1024);
    }
  }
  auto wanted = wrap_long(int64_t(p.idle_speed) +
                          fixed_multiply(p.max_speed - p.idle_speed, (int(s.throttle) + 1024) >> 1, 10) -
                          fixed_multiply(pitch < 0 ? 250 : 62, pitch, 10));
  s.body[1] = approach_long(s.body[1], wanted, integrate(p.airspeed_closing, delta));
  auto current = rotation_transform(s.angles);
  auto drag = rotate_vector({s.body[0], 0, s.body[2]}, current);
  for(size_t i{0}; i < 2; ++i) {
    drag[i] = fixed_multiply(p.drag, drag[i], 10);
  }
  drag = rotate_vector(drag, s.inverse);
  for(size_t i{0}; i < 3; ++i) {
    s.body[i] = wrap_long(int64_t(s.body[i]) - integrate(drag[i], delta));
  }
  s.world = rotate_vector(s.body, current);
  auto old = s.rates;
  vec3<int16_t> damping{};
  auto ceiling = wrap_long(int64_t(p.idle_altitude) +
                           fixed_multiply(wrap_long(int64_t(s.body[1]) - p.idle_speed), p.ceiling_slope, 16));
  auto elevator = damage[2] || damage[3] ? (-int(model_cosine(roll))) >> 6 : axes[1];
  int32_t pc;
  if(elevator) {
    pc = fixed_multiply(p.pitch_cap, elevator, 8);
  } else {
    pc = (-pitch) >> (p.pitch_level_shift & 31);
    damping[0] = wrap_word(-int64_t(fixed_multiply(p.angular_damping, old[0], 10)));
  }
  auto yc = fixed_multiply(p.yaw_cap, wrap_long(-int64_t(axes[2])), 8);
  auto above = wrap_long(int64_t(s.position[2]) - ground);
  if(above > ceiling) {
    auto push = wrap_word(-int64_t(fixed_multiply(10, wrap_long(int64_t(above) - ceiling), 10)));
    yc = wrap_word(fixed_multiply(model_cosine(roll - 16384), push, 14));
    pc = std::min<int32_t>(pc, wrap_word(fixed_multiply(model_cosine(roll), push, 14)));
  }
  auto aileron = axes[0];
  if(damage[3]) {
    aileron = 256;
  } else if(damage[2]) {
    aileron = -256;
  } else if(damage[1]) {
    if(roll < 4096) {
      aileron = wrap_long(int64_t(aileron) + wrap_word(fixed_multiply(20, wrap_word(4096 - roll), 14)));
    }
  } else if(damage[0] && roll > -4096) {
    aileron = wrap_long(int64_t(aileron) - wrap_word(fixed_multiply(20, wrap_word(roll + 4096), 14)));
  }
  s.bank_rate =
      (absolute(roll) < 16384 ? -roll : int(wrap_word(roll + 32768))) >> (p.bank_heading_shift & 31);
  int32_t rc;
  if(aileron) {
    rc = fixed_multiply(p.roll_cap, aileron, 8);
    if((aileron > 0 && old[1] < 0) || (aileron < 0 && old[1] > 0)) {
      damping[1] = wrap_word(-int64_t(fixed_multiply(p.angular_damping, old[1], 10)));
    }
  } else {
    rc = (-roll) >> (p.roll_level_shift & 31);
    damping[1] = wrap_word(-int64_t(fixed_multiply(p.angular_damping, old[1], 10)));
    if(absolute(int(old[1]) + damping[1]) > absolute(roll)) {
      rc = 0;
      damping[1] = wrap_word(-int(old[1]) - absolute(roll));
    }
  }
  vec3<int16_t> commands{clamp(wrap_word(pc), p.pitch_command_cap), clamp(wrap_word(rc), p.turn_command_cap),
                         clamp(wrap_word(yc), p.turn_command_cap)};
  damping[2] = wrap_word(-int64_t(fixed_multiply(p.angular_damping, old[2], 10)));
  std::array<int, 3> caps{p.pitch_cap, p.roll_cap, p.yaw_cap};
  vec3<int16_t> mean;
  for(size_t i{0}; i < 3; ++i) {
    auto acceleration = wrap_word(int(commands[i]) + damping[i]);
    s.rates[i] = clamp(wrap_word(int(old[i]) + integrate(acceleration, delta)), caps[i]);
    mean[i] = integrate((int(old[i]) + s.rates[i]) >> 1, delta);
  }
  s.angles = transform_angles(compose_transforms(rotation_transform(mean), current));
  s.angles[2] = wrap_word(int(s.angles[2]) + integrate(s.bank_rate, delta));
  auto frame = rotation_transform(s.angles);
  frame.translation = s.position;
  s.inverse = inverse_transform(frame);
  auto old_speed = wrap_word(s.body[1]);
  s.body = rotate_vector(s.world, s.inverse);
  if(old_speed > s.body[1]) {
    s.body[1] =
        wrap_long(int64_t(s.body[1]) + fixed_multiply(900, wrap_long(int64_t(old_speed) - s.body[1]), 10));
    s.world = rotate_vector(s.body, frame);
  }
}
} // namespace earthsiege2

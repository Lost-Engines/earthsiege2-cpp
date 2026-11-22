#include "flyer_control.h"
#include <algorithm>
#include <cstdlib>
#include "simulation/fixed_math.h"
#include "simulation/projectile_motion.h"
namespace earthsiege2 {
namespace {
auto short_product(int32_t a, int32_t b)->int32_t {
  return fixed_multiply(a, wrap_word(b), 14);
}
} // anonymous namespace
auto flyer_pitch(flyer_controls const &s, int16_t demand)->int32_t {
  auto term = wrap_word(fixed_multiply(int(demand) - s.angles[0], 1500, 16));
  return wrap_word(short_product(model_cosine(s.angles[1]), term)) - fixed_multiply(s.rates[0], 8000, 16);
}
auto flyer_altitude(flyer_controls const &s, int32_t altitude)->int32_t {
  auto demand = s.backing ? wrap_word(s.angles[0] + fixed_multiply(s.backing_pitch, 4000, 8))
                          : direction_angle(10000, wrap_long(int64_t(altitude) - s.position[2]));
  return flyer_pitch(s, demand);
}
auto flyer_steer(flyer_controls const &s, int16_t turn, int32_t elevator, flyer_target const *leader)
->std::array<int32_t, 4> {
  auto bank_rate = wrap_word(s.bank_rate);
  if(leader) {
    bank_rate = wrap_word(
        bank_rate - fixed_multiply(wrap_word(short_product(leader->feedforward,
                                                           model_cosine(s.angles[2] - leader->heading))),
                                   200, 16));
  }
  int bank = wrap_word(fixed_multiply(-int(turn), 2500, 16) + fixed_multiply(bank_rate, 32000, 16) +
                       fixed_multiply(s.rates[1], -5000, 16)),
      rudder{};
  auto hold = [&](int16_t wanted){
    return fixed_multiply(int(wanted) - s.angles[1], 2500, 16) + fixed_multiply(s.rates[1], -5000, 16);
  };
  if(s.angles[1] >= s.bank_limit - 1500 && bank > 0) {
    bank = hold(s.bank_limit);
  } else if(s.angles[1] <= -(s.bank_limit - 1500) && bank < 0) {
    bank = hold(wrap_word(-s.bank_limit));
  } else if(std::min(32767, std::abs(int(turn))) < 2000) {
    if(s.angles[1] < 800) {
      rudder = fixed_multiply(-int(turn), 4000, 16);
    }
    bank = hold(0);
  }
  auto square = [](int32_t v){
    return std::clamp((wrap_long(int64_t(v) * v) >> 8) * (v < 0 ? -1 : 1), -256, 256);
  };
  return {square(bank), square(elevator), rudder, 0};
}
auto flyer_formation_throttle(flyer_controls const &s, flyer_target const &t, int16_t distance, int16_t turn,
                              int16_t lead)->int16_t {
  auto angle = wrap_word(turn + s.angles[2] - t.heading);
  auto projected = wrap_word(short_product(distance, model_cosine(angle)));
  auto correction = (wrap_word(projected - lead) >> 1) + wrap_word((t.speed - s.nominal) * 8);
  return std::clamp<int16_t>(wrap_word(s.formation_throttle + correction), 140, 256);
}
auto flyer_attack(flyer_controls &s, flyer_target const &t, int16_t projectile_speed)->flyer_attack_result {
  auto aim = t.position;
  auto distance = fast_distance_2d(wrap_long(int64_t(aim[0]) - s.position[0]),
                                   wrap_long(int64_t(aim[1]) - s.position[1]));
  auto speed = s.phase == 1 && distance < 65000 ? projectile_speed : s.speed;
  if(speed > 0 && t.speed) {
    auto lead =
        wrap_word(wrap_long(int64_t(wrap_word(std::min(distance, 200000) >> 3)) * t.speed * 8) / speed);
    aim[0] = wrap_long(int64_t(aim[0]) + wrap_word((int64_t(lead) * model_cosine(t.heading + 16384)) >> 14));
    aim[1] = wrap_long(int64_t(aim[1]) + wrap_word((int64_t(lead) * model_cosine(t.heading)) >> 14));
  }
  auto errors = aim_angles(s.position, aim);
  auto turn = wrap_word(errors[2] - s.angles[2]);
  int elevator;
  if(!s.phase) {
    turn = wrap_word(turn + 32768);
    s.missile = 0;
    if(distance > 90000) {
      s.phase = 1;
    }
    elevator = flyer_altitude(s, wrap_long(int64_t(aim[2]) + 10000));
  } else if(distance < 65000) {
    elevator = s.backing ? flyer_altitude(s, 0) : flyer_pitch(s, errors[0]);
    if(turn < -8192 || turn >= 8192 || s.position[2] - aim[2] < 3000 || distance < 10000) {
      s.phase = 0;
    }
  } else {
    elevator = flyer_altitude(s, wrap_long(int64_t(aim[2]) + 10000));
  }
  flyer_attack_result result;
  auto pitch = wrap_word(errors[0] - s.angles[0]);
  if(s.phase && distance < 65000 && turn >= -1000 && turn < 1000 && pitch >= -1000 && pitch < 1000 &&
     s.aim_gate >= -10 && s.aim_gate < 10) {
    s.refire = countdown(s.refire, s.delta);
    if(!s.refire) {
      auto world = rotation_transform(s.angles);
      world.translation = s.position;
      auto shot = [&](shot_kind kind, int x){
        shot_request r;
        r.kind = kind;
        r.projectile = kind == shot_kind::bullet ? 2 : -1;
        r.subtype = kind == shot_kind::bullet ? 2 : 0;
        r.frame = world;
        r.frame.translation = transform_point({x, 200, -100}, world);
        r.angles = s.angles;
        r.speed = kind == shot_kind::rocket ? s.nominal : 0;
        result.shots.push_back(r);
      };
      if(!s.missile && distance < 30000) {
        shot(shot_kind::rocket, 500);
        s.missile = 1;
      } else {
        shot(shot_kind::bullet, 500);
        shot(shot_kind::bullet, -500);
      }
      s.refire = 1500;
    }
  }
  s.formation_throttle = 180;
  result.axes = flyer_steer(s, turn, elevator);
  return result;
}
} // namespace earthsiege2

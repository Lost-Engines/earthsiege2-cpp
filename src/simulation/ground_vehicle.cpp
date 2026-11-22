#include "ground_vehicle.h"
#include <algorithm>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
namespace {
auto distance(vec3<int32_t> const &a, vec3<int32_t> const &b)->int32_t {
  return fast_distance_2d(wrap_long(int64_t(a[0]) - b[0]), wrap_long(int64_t(a[1]) - b[1]));
}
auto offset_point(vec3<int32_t> p, int16_t bearing, int16_t length)->vec3<int32_t> {
  p[0] = wrap_long(int64_t(p[0]) + wrap_word(fixed_multiply(length, model_cosine(bearing + 16384), 14)));
  p[1] = wrap_long(int64_t(p[1]) + wrap_word(fixed_multiply(length, model_cosine(bearing), 14)));
  return p;
}
auto plane_frame(vec3<int16_t> const &angles)->model_transform {
  auto frame = rotation_transform(angles);
  // The original copies the XY submatrix even when the leader has pitch/roll.
  frame.basis[4] = frame.basis[5] = frame.basis[6] = frame.basis[7] = 0;
  frame.basis[8] = 16384;
  frame.type = 1;
  return frame;
}
} // anonymous namespace
void control_vehicle(ground_vehicle_state &s, int16_t turn, int16_t speed, int16_t delta) {
  s.timer = countdown(s.timer, delta);
  if(s.timer) {
    speed = s.backing ? -200 : 200;
  }
  s.speed = approach(s.speed, speed, 30).first;
  s.angles[2] = wrap_word(s.angles[2] + fixed_multiply(200, std::clamp(int(turn), -256, 256), 8));
}
auto drive_vehicle(ground_vehicle_state &s, vec3<int32_t> const &point, int16_t bearing, int16_t speed,
                   int16_t delta)->bool {
  auto range = distance(s.position, point);
  auto aim = offset_point(point, bearing, wrap_word(9000 - int64_t(range)));
  auto turn = int16_t(wrap_word(point_bearing(aim, s.position) - s.angles[2]) >> 4);
  control_vehicle(s, turn, speed ? speed : 170, delta);
  return range < 10000;
}
void follow_vehicle(ground_vehicle_state &s, ground_vehicle_state const &leader,
                    vec3<int16_t> const &original_angles, vec3<int32_t> const &offset, int16_t delta) {
  auto post = rotate_vector(offset, plane_frame(original_angles));
  for(size_t i = 0; i < 3; ++i) {
    post[i] = wrap_long(int64_t(post[i]) + leader.position[i]);
  }
  if(angle_magnitude(leader.angles[2] - s.angles[2]) < 16384) {
    vec3<int32_t> error;
    for(size_t i = 0; i < 3; ++i) {
      error[i] = wrap_long(int64_t(s.position[i]) - post[i]);
    }
    auto along = rotate_vector(error, inverse_transform(plane_frame(leader.angles)))[1];
    auto speed = int16_t(std::clamp(int(wrap_word(leader.speed - (along >> 5))), -150, 256));
    drive_vehicle(s, offset_point(post, leader.angles[2], 20000), leader.angles[2], speed, delta);
  } else {
    auto speed = int16_t(std::clamp(int(wrap_word(distance(s.position, post) >> 5)), -150, 256));
    auto turn = int16_t(wrap_word(point_bearing(post, s.position) - s.angles[2]) >> 4);
    control_vehicle(s, turn, speed, delta);
  }
}
void conform_to_terrain(vec3<int32_t> &position, vec3<int16_t> &angles, int16_t radius,
                         std::function<int32_t(vec3<int32_t> const &)> const &height) {
  auto frame = rotation_transform(angles);
  frame.translation = position;
  std::array<vec3<int32_t>, 4> offsets{{{0, radius, 0}, {0, -radius, 0}, {-radius, 0, 0}, {radius, 0, 0}}};
  std::array<int32_t, 4> z;
  for(size_t i = 0; i < 4; ++i) {
    z[i] = height(transform_point(offsets[i], frame));
  }
  position[2] = wrap_long(int64_t(z[0]) + z[1] + z[2] + z[3]) >> 2;
  angles[0] = direction_angle(radius * 2, wrap_long(int64_t(z[0]) - z[1]));
  angles[1] = direction_angle(radius * 2, wrap_long(int64_t(z[2]) - z[3]));
}
auto move_vehicle(ground_vehicle_state &s, int16_t radius,
                  std::function<void(ground_vehicle_state &)> const &navigate,
                  std::function<int32_t(vec3<int32_t> const &)> const &height,
                  std::function<bool(ground_vehicle_state const &)> const &collision)->bool {
  auto old_position = s.position;
  auto old_angles = s.angles;
  navigate(s);
  auto frame = rotation_transform(s.angles);
  frame.translation = s.position;
  s.position = transform_point({0, s.speed, 0}, frame);
  frame.translation = s.position;
  conform_to_terrain(s.position, s.angles, radius, height);
  if(!collision(s)) {
    return false;
  }
  s.position = old_position;
  s.angles = old_angles;
  s.backing = s.speed > 0;
  s.speed = 0;
  s.timer = 3000;
  return true;
}
} // namespace earthsiege2

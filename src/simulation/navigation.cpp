#include "navigation.h"
#include <algorithm>
#include <cstdlib>
#include "fixed_math.h"
#include "model_math.h"
namespace earthsiege2 {
namespace {
auto ground_distance(vec3<int32_t> const &a, vec3<int32_t> const &b)->int32_t {
  return fast_distance_2d(wrap_long(int64_t(a[0]) - b[0]), wrap_long(int64_t(a[1]) - b[1]));
}
} // anonymous namespace
auto point_bearing(vec3<int32_t> const &target, vec3<int32_t> const &observer)->int16_t {
  return wrap_word(direction_angle(wrap_long(int64_t(target[0]) - observer[0]),
                                   wrap_long(int64_t(target[1]) - observer[1])) -
                   16384);
}
auto angle_magnitude(int32_t angle)->int {
  return std::min(std::abs(int(wrap_word(angle))), 32767);
}
auto steer_to_point(navigation_unit &unit, vec3<int32_t> const &point, bool &arrived)->steering_command {
  auto distance = ground_distance(unit.position, point);
  auto sprint = unit.standing && distance > 30000;
  if(sprint && unit.turbo_charge > 600) {
    unit.turbo_active = true;
  }
  arrived = distance < 10000;
  return {wrap_word(wrap_word(point_bearing(point, unit.position) - unit.heading) >> 6),
          wrap_word(sprint ? 256
                    : unit.cruise ? unit.cruise
                                  : 170),
          0};
}
auto steer_formation(navigation_unit const &unit, navigation_unit const &leader, vec3<int32_t> const &offset)
->steering_command {
  // Native formation uses the XY block of the leader's cached 3D matrix.
  // Pitch and bank affect that block, while the authored Z offset stays vertical.
  auto frame = rotation_transform({leader.pitch, leader.roll, leader.heading});
  auto post = rotate_vector({offset[0], offset[1], 0}, frame);
  post[2] = offset[2];
  for(size_t i{0}; i < 3; ++i) {
    post[i] = wrap_long(int64_t(post[i]) + leader.position[i]);
  }
  auto distance = ground_distance(unit.position, post);
  auto error = wrap_word(unit.heading - leader.heading);
  if(distance < 2000) {
    return {wrap_word((-int(error)) >> 6), 0, 0};
  }
  if(distance <= 25000 && !(leader.speed >= -25 && leader.speed < 25)) {
    if(angle_magnitude(error) < 8192) {
      vec3<int32_t> delta{};
      for(size_t i{0}; i < 3; ++i) {
        delta[i] = wrap_long(int64_t(unit.position[i]) - post[i]);
      }
      delta[2] = 0;
      delta = rotate_vector(delta, inverse_transform(frame));
      return {wrap_word(-((error >> 6) + (wrap_long(-int64_t(delta[0])) >> 5))),
              wrap_word(leader.speed + (wrap_long(-int64_t(delta[1])) >> 5)), 0};
    }
    return {int16_t(error > 0 ? -256 : 256), -256, 0};
  }
  return {wrap_word(wrap_word(point_bearing(post, unit.position) - unit.heading) >> 6),
          wrap_word(distance < 25000 ? distance >> 7 : 256), 0};
}
auto follow_route(navigation_unit &unit, std::span<vec3<int32_t> const> points, int16_t &cursor, bool closed)
->steering_command {
  auto next = int(cursor) + 1;
  auto count = int(points.size()) + int(closed);
  if(points.empty() || next < 0 || next >= count) {
    return {};
  }
  bool arrived{false};
  auto command = steer_to_point(unit, points[size_t(next) == points.size() ? 0 : size_t(next)], arrived);
  if(arrived) {
    cursor = wrap_word(cursor + 1);
    if(closed && cursor == count - 1) {
      cursor = 0;
    }
  }
  return command;
}
auto navigate(navigation_unit &unit, navigation_unit const &leader, bool is_leader,
              vec3<int32_t> const &offset, std::span<vec3<int32_t> const> points, int16_t &cursor,
              bool closed)->steering_command {
  steering_command command;
  bool arrived{false};
  if(unit.standing) {
    command = steer_to_point(unit, unit.destination, arrived);
  } else if(is_leader) {
    command = follow_route(unit, points, cursor, closed);
  } else {
    command = steer_formation(unit, leader, offset);
  }
  unit.radar = leader.player ? unit.scan_order : unit.radar_setting;
  return command;
}
} // namespace earthsiege2

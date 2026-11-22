#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct steering_command {
  int16_t turn{0};
  int16_t speed{0};
  int16_t mode{0};
  auto operator==(steering_command const &) const->bool = default;
};
struct navigation_unit {
  vec3<int32_t> position{};
  vec3<int32_t> destination{};
  int16_t heading{0};
  int16_t speed{0};
  int16_t cruise{0};
  int16_t standing{0};
  int16_t pitch{0};
  int16_t roll{0};
  int32_t turbo_charge{0};
  bool turbo_active{false};
  bool radar_setting{false};
  bool scan_order{false};
  bool player{false};
  bool radar{false};
};
auto point_bearing(vec3<int32_t> const &target, vec3<int32_t> const &observer)->int16_t;
auto angle_magnitude(int32_t angle)->int;
auto steer_to_point(navigation_unit &unit, vec3<int32_t> const &point, bool &arrived)->steering_command;
auto steer_formation(navigation_unit const &unit, navigation_unit const &leader, vec3<int32_t> const &offset)
->steering_command;
auto follow_route(navigation_unit &unit, std::span<vec3<int32_t> const> points, int16_t &cursor, bool closed)
->steering_command;
// The caller centres the torso after applying this command.
auto navigate(navigation_unit &unit, navigation_unit const &leader, bool is_leader,
              vec3<int32_t> const &offset, std::span<vec3<int32_t> const> points, int16_t &cursor,
              bool closed)->steering_command;
} // namespace earthsiege2

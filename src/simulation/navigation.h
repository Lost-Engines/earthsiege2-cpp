#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct steering_command {
  int16_t turn{}, speed{}, mode{};
  auto operator==(steering_command const &) const -> bool = default;
};
struct navigation_unit {
  vec3<int32_t> position{}, destination{};
  int16_t heading{}, speed{}, cruise{}, standing{};
  int16_t pitch{}, roll{};
  int32_t turbo_charge{};
  bool turbo_active{}, radar_setting{}, scan_order{}, player{}, radar{};
};
auto point_bearing(vec3<int32_t> const &target, vec3<int32_t> const &observer) -> int16_t;
auto angle_magnitude(int32_t angle) -> int;
auto steer_to_point(navigation_unit &unit, vec3<int32_t> const &point, bool &arrived) -> steering_command;
auto steer_formation(navigation_unit const &unit, navigation_unit const &leader, vec3<int32_t> const &offset)
    -> steering_command;
auto follow_route(navigation_unit &unit, std::span<vec3<int32_t> const> points, int16_t &cursor, bool closed)
    -> steering_command;
// The caller centres the torso after applying this command.
auto navigate(navigation_unit &unit, navigation_unit const &leader, bool is_leader,
              vec3<int32_t> const &offset, std::span<vec3<int32_t> const> points, int16_t &cursor,
              bool closed) -> steering_command;
} // namespace earthsiege2

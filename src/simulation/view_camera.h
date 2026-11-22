#pragma once
#include <functional>
#include <optional>
#include "simulation/model_math.h"
namespace earthsiege2 {
struct camera_pose {
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
};
struct camera_trail {
  std::array<camera_pose, 50> samples{};
  std::array<int32_t, 50> lengths{};
  int cursor{0};
  void prime(camera_pose const &pose);
  void record(camera_pose const &pose, int16_t delta);
  auto delayed() const->camera_pose;
};
struct view_camera : camera_pose {
  int16_t mode{1};
  int16_t distance{0};
  int16_t speed{0};
  vec3<int16_t> orbit{};
  vec3<int16_t> rates{};
  vec3<int16_t> centre{};
  vec3<int16_t> eye{};
  bool locked{false};
  void attach(vec3<int16_t> const &offset);
  void steer(int16_t horizontal, int16_t vertical, bool trigger);
  void update(camera_pose const &subject, camera_trail const &trail,
              std::function<int32_t(vec2<int32_t>)> const &height,
              std::function<std::optional<vec3<int16_t>>(vec2<int32_t>)> const &normal);
};
} // namespace earthsiege2

#pragma once
#include "simulation/navigation.h"
namespace earthsiege2 {
struct avoidance_body {
  int id{0};
  vec3<int32_t> position{};
  int16_t collision_radius{0};
  bool pending{false};
};
struct avoidance_state : avoidance_body {
  vec3<int16_t> angles{};
  int16_t speed{0};
  int16_t bias{0};
  int16_t reverse_speed{0};
  int32_t unstick{0};
  bool backing{false};
  bool leader_player{false};
};
class avoidance_world {
public:
  virtual ~avoidance_world() = default;
  virtual auto height(vec3<int32_t> const &position)->int32_t = 0;
  virtual auto shape(vec3<int32_t> const &start, vec3<int32_t> const &end)->std::optional<int32_t> = 0;
  virtual auto terrain(vec3<int32_t> const &start, vec3<int32_t> const &end)
->std::optional<vec3<int32_t>> = 0;
};
void avoid_obstacles(avoidance_state const &self, std::span<avoidance_body const> others,
                     std::span<vec2<int32_t> const> firing_line, steering_command &command,
                     bool ignore_probes, avoidance_world &world);
} // namespace earthsiege2

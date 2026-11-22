#pragma once
#include "resources/herc.h"
#include "simulation/animation_thread.h"
namespace earthsiege2 {
struct shadow_anchor {
  bool present{true};
  vec3<int32_t> position{0, 0, -100000};
  int16_t heading{0};
  bool cached{false};
};
struct footstep_state {
  std::array<uint8_t, 8> latches{};
  std::vector<shadow_anchor> shadows;
};
class footstep_effects {
public:
  virtual ~footstep_effects() = default;
  virtual void sound(int id, vec3<int32_t> const &position) = 0;
  virtual void kick() = 0;
};
// Part IDs are resolved through the finest model, including its full hierarchy.
auto model_part_node(model_part const &root, int16_t id)->int16_t;
void update_footsteps(footstep_state &state, chassis_profile const &type, model_part const &root,
                      std::span<model_transform const> nodes, animation_state const &animation,
                      vec3<int32_t> const &position, vec3<int16_t> const &angles, vec3<int32_t> const &eye,
                      bool player, int16_t rate, footstep_effects &effects);
} // namespace earthsiege2

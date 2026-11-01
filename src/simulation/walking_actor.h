#pragma once
#include "simulation/walking.h"
namespace earthsiege2 {
// Shared control/movement state. A mission moves first, then accepts the next
// control settings, so this tick's input drives the following movement pass.
class walking_actor {
  walking_controller gait;
  walking_state motion;
  void sync_from_gait();

public:
  walking_actor(chassis_profile const &profile, animation_list const &animation, vec3<int32_t> position = {},
                vec3<int16_t> angles = {}, bool player = false);
  auto state() -> walking_state & {
    return motion;
  }
  auto state() const -> walking_state const & {
    return motion;
  }
  auto controller() -> walking_controller & {
    return gait;
  }
  auto controller() const -> walking_controller const & {
    return gait;
  }
  void move(model_instance &pose, int16_t delta, random_state &random, walking_contacts &contacts);
  auto ram_move(model_instance &pose, int16_t delta, walking_contacts &contacts) -> bool;
  void drive(int16_t turn, int16_t desired, int16_t delta, gait_context &context, gait_effects &effects,
             bool ignore_obstacles = false);
  void pilot(int16_t turn, int16_t throttle_axis, int16_t delta, gait_context &context, gait_effects &effects,
             bool incremental = true, int16_t lever_direction = 0);
};
} // namespace earthsiege2

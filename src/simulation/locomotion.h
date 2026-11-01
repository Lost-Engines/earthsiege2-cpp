#pragma once
#include "resources/herc.h"
#include "simulation/animation_thread.h"
namespace earthsiege2 {
auto normalise_chassis(chassis_profile const &stored) -> chassis_profile;
struct throttle_result {
  int16_t throttle{}, steer{};
  int32_t desired_speed{};
  bool dirty{};
};
auto apply_throttle(int16_t throttle, int16_t steer, int16_t axis, chassis_profile const &runtime,
                    bool incremental = true, int16_t direction = 0) -> throttle_result;
struct gait_state {
  int16_t speed{}, heading{}, turn_rate{}, animation_rate{};
};
// Intact walking control. Damage, turbo and AI avoidance supply the requested speed in the actor layer.
class walking_controller {
  chassis_profile type;
  animation_thread thread;
  gait_state current;
  auto update_gait(int16_t turn, int16_t previous) -> bool;
  auto turn_tent(int speed, bool suppressed) const -> int;

public:
  walking_controller(chassis_profile const &stored, animation_list const &animation);
  void control(int16_t turn, int16_t desired, int16_t delta);
  void advance_animation(int16_t delta);
  auto state() const -> gait_state const & {
    return current;
  }
  auto state() -> gait_state & {
    return current;
  }
  auto playback() -> animation_thread & {
    return thread;
  }
  auto playback() const -> animation_thread const & {
    return thread;
  }
  auto profile() const -> chassis_profile const & {
    return type;
  }
};
} // namespace earthsiege2

#pragma once
#include "resources/herc.h"
#include "simulation/animation_thread.h"
namespace earthsiege2 {
auto normalise_chassis(chassis_profile const &stored)->chassis_profile;
struct body_centre_result {
  int16_t steering{0};
  int16_t twist{0};
  bool finished{false};
};
auto centre_body_axes(int16_t heading, int16_t twist, int16_t target, int16_t speed)->body_centre_result;
struct throttle_result {
  int16_t throttle{0};
  int16_t steer{0};
  int32_t desired_speed{0};
  bool dirty{false};
};
auto apply_throttle(int16_t throttle, int16_t steer, int16_t axis, chassis_profile const &runtime,
                    bool incremental = true, int16_t direction = 0)->throttle_result;
struct gait_state {
  int16_t speed{0};
  int16_t heading{0};
  int16_t turn_rate{0};
  int16_t animation_rate{0};
};
struct gait_context {
  bool player{true};
  bool immobile{false};
  bool legs_damaged{false};
  bool legs_crippled{false};
  bool reactor_degraded{false};
  bool reactor_critical{false};
  bool backing{false};
  bool collapsed{false};
  bool turbo_engaged{false};
  int32_t backoff{0};
  int16_t turbo_damage{0};
  std::optional<vec3<int16_t>> normal;
  model_transform body;
};
class gait_effects {
public:
  virtual ~gait_effects() = default;
  virtual void avoid(int16_t &turn, int16_t &desired, bool ignore, gait_context const &context) = 0;
  virtual void spread_damage(int16_t maximum, int16_t odds) = 0;
  virtual void sound(int id) = 0;
};
// Animation-driven walking control, before root-motion integration.
class walking_controller {
  chassis_profile type;
  animation_thread thread;
  gait_state current;
  auto update_gait(int16_t &turn, int16_t previous, gait_context &context, gait_effects &effects)->bool;
  auto turn_tent(int speed, bool suppressed) const->int;

public:
  walking_controller(chassis_profile const &stored, animation_list const &animation);
  void control(int16_t turn, int16_t desired, int16_t delta);
  void control(int16_t turn, int16_t desired, int16_t delta, gait_context &context, gait_effects &effects,
               bool ignore_obstacles = false);
  void advance_animation(int16_t delta);
  auto state() const->gait_state const & {
    return current;
  }
  auto state()->gait_state & {
    return current;
  }
  auto playback()->animation_thread & {
    return thread;
  }
  auto playback() const->animation_thread const & {
    return thread;
  }
  auto profile() const->chassis_profile const & {
    return type;
  }
};
} // namespace earthsiege2

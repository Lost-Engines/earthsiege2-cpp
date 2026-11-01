#pragma once
#include "simulation/animation_thread.h"
#include "simulation/model_rig.h"
#include <memory>
namespace earthsiege2 {
struct torso_state {
  int16_t twist_rate{}, pitch_rate{}, twist{}, pitch{};
  auto operator==(torso_state const &) const -> bool = default;
};
class torso_controller {
  chassis_profile const &profile;
  std::unique_ptr<animation_thread> twist_thread, pitch_thread;

public:
  torso_state state;
  explicit torso_controller(model_rig const &rig);
  void twist(int16_t axis, int16_t delta, std::optional<int16_t> snap = {});
  void pitch(int16_t axis, int16_t delta, std::optional<int16_t> snap = {});
  void centre(int16_t delta);
  auto track(vec3<int32_t> const &point, model_transform const &body, model_transform const &camera,
             int16_t eye_lift, int16_t delta, int32_t *range = nullptr) -> vec2<int16_t>;
  void pose(model_instance &instance) const;
};
} // namespace earthsiege2

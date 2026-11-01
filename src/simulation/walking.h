#pragma once
#include "simulation/locomotion.h"
#include "simulation/model_instance.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
struct walking_state {
  vec3<int32_t> position{}, saved_position{};
  vec3<int16_t> angles{};
  model_transform body;
  bool cached{};
  int16_t speed{}, throttle{}, rate{};
  int32_t unstick{};
  int16_t bias{};
  bool backing{}, throttle_dirty{}, player{}, sliding{};
  vec2<int32_t> slide_velocity{};
};
class walking_contacts {
public:
  virtual ~walking_contacts() = default;
  virtual auto height(vec3<int32_t> const &position) -> int32_t = 0;
  virtual auto blocked(walking_state &state, model_instance const &pose) -> bool = 0;
  virtual void sound(int id) = 0;
  // Evaluate other skeleton channels at the same point as the gait, including retries.
  virtual void animate(model_instance &) {}
  virtual void feet(walking_state &state, model_instance &pose) = 0;
};
auto ram_step(walking_state &state, animation_thread &thread, model_instance &pose,
              chassis_profile const &runtime, int16_t delta, walking_contacts &contacts) -> bool;
void walk_step(walking_state &state, animation_thread &thread, model_instance &pose,
               chassis_profile const &runtime, int16_t delta, random_state &random,
               walking_contacts &contacts);
} // namespace earthsiege2

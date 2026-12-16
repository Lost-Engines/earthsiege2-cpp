#pragma once
#include "simulation/locomotion.h"
#include "simulation/model_instance.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
struct walking_state {
  vec3<int32_t> position{};
  vec3<int32_t> saved_position{};
  vec3<int16_t> angles{};
  model_transform body;
  bool cached{false};
  int16_t speed{0};
  int16_t throttle{0};
  int16_t rate{0};
  int32_t unstick{0};
  int16_t bias{0};
  bool backing{false};
  bool throttle_dirty{false};
  bool player{false};
  bool sliding{false};
  vec2<int32_t> slide_velocity{};
};
class walking_contacts {
public:
  virtual ~walking_contacts() = default;
  virtual auto height(vec3<int32_t> const &position)->int32_t = 0;
  virtual auto blocked(walking_state &state, model_instance const &pose)->bool = 0;
  virtual void local_sound(int id) = 0;
  // Evaluate other skeleton channels at the same point as the gait, including retries.
  virtual void animate(model_instance &) {}
  virtual void feet(walking_state &state, model_instance &pose) = 0;
};
auto ram_step(walking_state &state, animation_thread &thread, model_instance &pose,
              chassis_profile const &runtime, int16_t delta, walking_contacts &contacts)->bool;
void walk_step(walking_state &state, animation_thread &thread, model_instance &pose,
               chassis_profile const &runtime, int16_t delta, random_state &random,
               walking_contacts &contacts);
} // namespace earthsiege2

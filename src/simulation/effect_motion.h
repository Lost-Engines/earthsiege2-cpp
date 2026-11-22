#pragma once
#include <functional>
#include <optional>
#include "resources/effects.h"
#include "simulation/model_math.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
struct effect_light_source {
  vec3<int32_t> position{};
  int16_t intensity{0};
  bool pending{false};
  uint64_t serial{0};
};
struct debris_state {
  vec3<int16_t> angles{};
  vec3<int16_t> velocity{};
  vec3<int32_t> position{};
  int16_t spin{0};
  int16_t radius{0};
  int16_t child{-1};
  int16_t death_effect{-1};
  int32_t timer{0};
};
struct debris_launch {
  int16_t pitch_min{6000};
  int16_t pitch_max{16000};
  int16_t speed{420};
  vec3<int32_t> carrier{};
};
// Allocation precedes construction; a full pool still consumes weighted group draws.
void throw_debris_group(debris_group const &group, model_transform const &frame, debris_launch const &launch,
                        random_state &random,
                        std::function<debris_state *(debris_piece const &)> const &allocate);
void throw_weapon_debris(debris_state &state, model_transform const &mount, vec3<int32_t> const &aim_point,
                         int16_t pitch, bool burst, random_state &random);
class debris_world {
public:
  virtual ~debris_world() = default;
  virtual auto height(vec3<int32_t> const &position)->int32_t = 0;
  virtual auto effect_available()->bool = 0;
  virtual void impact(int type, vec3<int32_t> const &position) = 0;
  virtual void debris(int group, vec3<int32_t> const &position, int pitch_min, int pitch_max, int speed) = 0;
};
void launch_debris(debris_state &state, int16_t mass, int16_t pitch, int16_t yaw, int16_t scale,
                   vec3<int32_t> const &carrier, random_state &random);
auto tick_debris(debris_state &state, int16_t delta, bool moon, int detail, debris_world &world)->bool;
struct fire_state {
  int16_t frame{0};
  int16_t timer{64};
  int16_t loops{30};
  vec3<int32_t> position{};
};
struct fire_attachment {
  int cluster{-1};
  bool origin{false};
  vec3<int16_t> local{};
  model_transform owner;
  std::optional<model_transform> bone;
};
struct fire_tick_result {
  bool finished{false};
  bool move_sound{false};
};
auto tick_fire(fire_state &fire, int frames, int16_t delta, fire_attachment const &attachment,
               vec3<int32_t> const &camera, int32_t &closest)->fire_tick_result;
struct explosion_state {
  int16_t frame{0};
  int16_t timer{0};
};
auto tick_explosion(explosion_state &effect, int sequence, int frames, int16_t interval, int16_t delta)
->bool;
} // namespace earthsiege2

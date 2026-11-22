#pragma once
#include "simulation/firing.h"
#include "simulation/flight.h"
namespace earthsiege2 {
struct flyer_controls {
  vec3<int16_t> angles{};
  vec3<int16_t> rates{};
  vec3<int32_t> position{};
  int32_t bank_rate{0};
  int32_t ground{0};
  int16_t bank_limit{14000};
  int16_t backing_pitch{0};
  int16_t nominal{1000};
  int16_t speed{1000};
  int16_t formation_throttle{256};
  int16_t phase{0};
  int16_t missile{0};
  int16_t refire{0};
  int16_t aim_gate{0};
  int16_t delta{81};
  bool backing{false};
};
struct flyer_target {
  vec3<int32_t> position{};
  int16_t heading{0};
  int16_t speed{0};
  int16_t feedforward{0};
};
auto flyer_pitch(flyer_controls const &state, int16_t demand)->int32_t;
auto flyer_altitude(flyer_controls const &state, int32_t altitude)->int32_t;
auto flyer_steer(flyer_controls const &state, int16_t turn, int32_t elevator,
                 flyer_target const *leader = nullptr)->std::array<int32_t, 4>;
auto flyer_formation_throttle(flyer_controls const &state, flyer_target const &leader, int16_t distance,
                              int16_t turn, int16_t lead = 8192)->int16_t;
struct flyer_attack_result {
  std::array<int32_t, 4> axes{};
  std::vector<shot_request> shots;
};
auto flyer_attack(flyer_controls &state, flyer_target const &target, int16_t projectile_speed)
->flyer_attack_result;
} // namespace earthsiege2

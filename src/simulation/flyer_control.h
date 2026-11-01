#pragma once
#include "simulation/firing.h"
#include "simulation/flight.h"
namespace earthsiege2 {
struct flyer_controls {
  vec3<int16_t> angles{}, rates{};
  vec3<int32_t> position{};
  int32_t bank_rate{}, ground{};
  int16_t bank_limit{14000}, backing_pitch{}, nominal{1000}, speed{1000}, formation_throttle{256};
  int16_t phase{}, missile{}, refire{}, aim_gate{}, delta{81};
  bool backing{};
};
struct flyer_target {
  vec3<int32_t> position{};
  int16_t heading{}, speed{}, feedforward{};
};
auto flyer_pitch(flyer_controls const &state, int16_t demand) -> int32_t;
auto flyer_altitude(flyer_controls const &state, int32_t altitude) -> int32_t;
auto flyer_steer(flyer_controls const &state, int16_t turn, int32_t elevator,
                 flyer_target const *leader = nullptr) -> std::array<int32_t, 4>;
auto flyer_formation_throttle(flyer_controls const &state, flyer_target const &leader, int16_t distance,
                              int16_t turn, int16_t lead = 8192) -> int16_t;
struct flyer_attack_result {
  std::array<int32_t, 4> axes{};
  std::vector<shot_request> shots;
};
auto flyer_attack(flyer_controls &state, flyer_target const &target, int16_t projectile_speed)
    -> flyer_attack_result;
} // namespace earthsiege2

#pragma once
#include <functional>
#include "simulation/navigation.h"
namespace earthsiege2 {
struct ground_vehicle_state {
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
  int16_t speed{0};
  int16_t timer{0};
  bool backing{false};
};
// SimObject_ConformToTerrain: retain pitch and roll between four-probe fits.
void conform_to_terrain(vec3<int32_t> &position, vec3<int16_t> &angles, int16_t radius,
                         std::function<int32_t(vec3<int32_t> const &)> const &height);
void control_vehicle(ground_vehicle_state &state, int16_t turn, int16_t speed, int16_t delta);
auto drive_vehicle(ground_vehicle_state &state, vec3<int32_t> const &destination, int16_t direction,
                   int16_t speed, int16_t delta)->bool;
void follow_vehicle(ground_vehicle_state &state, ground_vehicle_state const &leader,
                    vec3<int16_t> const &original_leader_angles, vec3<int32_t> const &offset, int16_t delta);
auto move_vehicle(ground_vehicle_state &state, int16_t radius,
                  std::function<void(ground_vehicle_state &)> const &navigate,
                  std::function<int32_t(vec3<int32_t> const &)> const &height,
                  std::function<bool(ground_vehicle_state const &)> const &collision)->bool;
} // namespace earthsiege2

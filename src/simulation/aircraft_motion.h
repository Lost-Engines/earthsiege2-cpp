#pragma once
#include "simulation/flight.h"
namespace earthsiege2 {
struct aircraft_status {
  std::vector<int16_t> health;
  bool immobile{false};
  bool dead{false};
  bool player{false};
  bool heard{false};
  bool cached{false};
};
class aircraft_world {
public:
  virtual ~aircraft_world() = default;
  virtual auto height(vec3<int32_t> const &p)->int32_t = 0;
  virtual auto ray(model_transform const &frame, int32_t distance, int16_t radius)->bool = 0;
  virtual void damage(int16_t component, vec3<int32_t> const &p, int16_t armour, int16_t shield) = 0;
  virtual void debris(int16_t group, vec3<int32_t> const &p) = 0;
  virtual void sound_start(int id) = 0;
  virtual void sound_stop(int id) = 0;
  virtual void sound_pitch(int id, uint16_t pitch) = 0;
  virtual void sound_position(int id, vec3<int32_t> const &p) = 0;
  virtual void converge(int32_t distance) = 0;
};
void move_aircraft(flight_state &state, aircraft_status &status, int16_t delta, bool landskimmer,
                   vec3<int32_t> const &camera, std::optional<vec3<int32_t>> const &target,
                   aircraft_world &world);
} // namespace earthsiege2

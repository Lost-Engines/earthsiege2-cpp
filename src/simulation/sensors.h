#pragma once
#include "simulation/targeting.h"
namespace earthsiege2 {
struct sensor_unit : combatant {
  // +0xa2 suppresses mission actions; missile-lock spoofing is a different field.
  bool waiting{false};
  bool active{false};
  bool action_held{false};
  bool action{false};
  bool defeat_action{false};
  int32_t sight_height{500};
  // Structure getters share a static transform; HERC nodes are per-instance.
  bool shared_sight_transform{false};
  bool omnidirectional{false};
  int16_t los_timer{0};
  int16_t decay_timer{0};
  std::vector<uint8_t> los;
};
class sensor_world {
public:
  virtual ~sensor_world() = default;
  virtual auto clear_ray(vec3<int32_t> const &from, vec3<int32_t> const &to)->bool = 0;
  virtual void engage(int id) = 0;
  virtual void sighted(int observer, int target) = 0;
};
auto sensor_line_of_sight(sensor_unit &self, sensor_unit const &other, random_state &random,
                          sensor_world &world)->bool;
void share_contact(std::span<sensor_unit> objects, sensor_unit &self, sensor_unit &target,
                   sensor_world &world);
void tick_sensors(std::span<sensor_unit> objects, int16_t delta, random_state &random, sensor_world &world);
} // namespace earthsiege2

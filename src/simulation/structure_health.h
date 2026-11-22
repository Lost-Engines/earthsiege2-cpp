#pragma once
#include "resources/structures.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
// Collision switches on the live destroyed flag and collapse countdown, not
// the initial condition or the later visual replacement with a hulk.
auto structure_uses_collision_sphere(structure_type const &type, bool dead, int16_t stages)->bool;
auto structure_uses_collision_volume(structure_type const &type, bool dead, int16_t stages)->bool;
struct structure_part_state {
  int16_t damage{0};
  int16_t timer{0};
  int16_t stages{0};
  int owner{-1};
};
struct structure_health {
  std::vector<structure_part_state> parts;
  std::vector<int16_t> active;
  bool dead{false};
  bool radar{false};
  bool hidden{false};
  bool hulk{false};
  vec3<int32_t> position{};
  int16_t timer{0};
  explicit structure_health(structure_type const &type);
  auto fraction(structure_type const &type) const->int;
  auto every_part_gone(structure_type const &type) const->bool;
};
class structure_effects {
public:
  virtual ~structure_effects() = default;
  virtual void neutralised(int owner, bool was_dead) = 0;
  virtual auto effect_available()->bool = 0;
  virtual void explosion(int type, vec3<int32_t> const &position) = 0;
  virtual void debris(size_t component) = 0;
  virtual void fire(int shape, vec3<int16_t> const &point) = 0;
  virtual void pose(int rate) = 0;
};
void damage_structure(structure_health &state, structure_type const &type, int16_t component, int16_t amount,
                      int owner, random_state &random, structure_effects &effects);
void tick_structure(structure_health &state, structure_type const &type, std::span<uint16_t> cells,
                    std::span<uint16_t const> cell_counts, vec3<int16_t> const &angles, int16_t delta,
                    int detail, random_state &random, structure_effects &effects, bool idle = true);
} // namespace earthsiege2

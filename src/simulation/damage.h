#pragma once
#include "resources/damage.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
auto add_damage(int16_t &current, int16_t maximum, int16_t &incoming)->bool;
class damage_effects {
public:
  virtual ~damage_effects() = default;
  virtual void destroyed(size_t component, bool &major_effect) = 0;
};
struct component_health {
  std::vector<int16_t> main;
  std::vector<int16_t> internals;
  std::vector<int16_t> active;
  explicit component_health(damage_table const &table);
  auto readouts(damage_table const &table) const->std::array<int16_t, 42>;
  auto maximum(damage_table const &table, size_t index) const->int32_t;
  auto percent(damage_table const &table, size_t index) const->int16_t;
  auto internal_percent(damage_table const &table, size_t index) const->int16_t;
  auto fully_destroyed(damage_table const &table, size_t index) const->bool;
  auto overall_percent(damage_table const &table) const->int16_t;
  auto spill(damage_table const &table, size_t index, int16_t incoming, random_state &random)->bool;
  auto apply(damage_table const &table, size_t index, int16_t incoming, random_state &random,
             damage_effects &effects)->bool;
};
struct shield_state {
  int16_t front{0};
  int16_t rear{0};
  int16_t balance{0};
  int16_t capacity{0};
  int16_t original{0};
  auto operator==(shield_state const &) const->bool = default;
};
auto recharge_shields(shield_state &state, int16_t budget)->int16_t;
auto hit_shield(shield_state &state, bool front, int16_t incoming)->int16_t;
} // namespace earthsiege2

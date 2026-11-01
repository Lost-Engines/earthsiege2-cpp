#pragma once
#include "simulation/damage.h"
#include "simulation/targeting.h"
#include "simulation/weapons.h"
namespace earthsiege2 {
struct systems_state {
  int16_t pool{}, reactor{}, selected{-1};
  shield_state shield;
  std::array<int16_t, 5> timers{};
  int16_t ecm_timer{};
  bool spoofed{}, changed{}, lamp{}, own_jammer{}, tone_seen{}, tone_phase{};
  std::array<bool, 5> locks{};
};
struct systems_context {
  bool player{}, flyer{}, active{}, unlimited{}, own_jammer_pod{}, own_jammer_button{};
  bool target_active{}, target_jammer{};
  std::optional<int16_t> targeting_damage;
};
class systems_world {
public:
  virtual ~systems_world() = default;
  virtual auto line_of_sight(int from, int to) -> bool = 0;
  virtual void tone(int id) = 0;
};
class weapon_tick_hooks {
public:
  virtual ~weapon_tick_hooks() = default;
  virtual void begin(size_t slot, weapon_state &weapon, int16_t delta) = 0;
  virtual void end(size_t slot, weapon_state &weapon) = 0;
};
auto arbitrate_power(std::span<weapon_state> mounts, int16_t budget, int16_t selected, bool player,
                     bool unlimited, int16_t delta, weapon_tick_hooks *hooks = nullptr) -> int16_t;
// One HERC at a time, in pool order. Other actors can still have last tick's jammer flag.
void tick_power_and_locks(std::span<weapon_state> mounts, std::span<projectile_type const> projectiles,
                          systems_state &state, systems_context const &context, combatant const &observer,
                          combatant const *target, int16_t delta, int32_t clock, random_state &random,
                          systems_world &world, weapon_tick_hooks *hooks = nullptr);
} // namespace earthsiege2

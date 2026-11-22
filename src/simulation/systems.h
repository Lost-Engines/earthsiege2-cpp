#pragma once
#include "simulation/damage.h"
#include "simulation/targeting.h"
#include "simulation/weapons.h"
namespace earthsiege2 {
struct systems_state {
  int16_t pool{0};
  int16_t reactor{0};
  int16_t selected{-1};
  shield_state shield;
  std::array<int16_t, 5> timers{};
  int16_t ecm_timer{0};
  bool spoofed{false};
  bool changed{false};
  bool lamp{false};
  bool own_jammer{false};
  bool tone_seen{false};
  bool tone_phase{false};
  std::array<bool, 5> locks{};
};
struct systems_context {
  bool player{false};
  bool flyer{false};
  bool active{false};
  bool unlimited{false};
  bool own_jammer_pod{false};
  bool own_jammer_button{false};
  bool target_active{false};
  bool target_jammer{false};
  std::optional<int16_t> targeting_damage;
};
class systems_world {
public:
  virtual ~systems_world() = default;
  virtual auto line_of_sight(int from, int to)->bool = 0;
  virtual void tone(int id) = 0;
};
class weapon_tick_hooks {
public:
  virtual ~weapon_tick_hooks() = default;
  virtual void begin(size_t slot, weapon_state &weapon, int16_t delta) = 0;
  virtual void end(size_t slot, weapon_state &weapon) = 0;
};
auto arbitrate_power(std::span<weapon_state> mounts, int16_t budget, int16_t selected, bool player,
                     bool unlimited, int16_t delta, weapon_tick_hooks *hooks = nullptr)->int16_t;
// One HERC at a time, in pool order. Other actors can still have last tick's jammer flag.
void tick_power_and_locks(std::span<weapon_state> mounts, std::span<projectile_type const> projectiles,
                          systems_state &state, systems_context const &context, combatant const &observer,
                          combatant const *target, int16_t delta, int32_t clock, random_state &random,
                          systems_world &world, weapon_tick_hooks *hooks = nullptr);
} // namespace earthsiege2

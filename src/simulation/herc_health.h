#pragma once
#include "simulation/behaviour.h"
#include "simulation/damage.h"
namespace earthsiege2 {
void fit_weapon_damage(damage_table &table, int16_t slot, weapon_template const &weapon);
struct herc_health_state {
  component_health components;
  shield_state shields;
  std::vector<bool> shadows;
  int16_t shadow_count{0};
  vec3<int32_t> position{};
  int target{-1};
  herc_state state{herc_state::deciding};
  bool immobile{false};
  bool destroyed{false};
  bool leg_damage{false};
  bool structural{false};
  bool engine_damage{false};
  bool engine_critical{false};
  bool radar{false};
  bool changed{false};
  bool hidden{false};
  explicit herc_health_state(damage_table const &table) : components(table) {}
};
struct herc_damage_context {
  std::vector<int16_t> mounts;
  std::optional<size_t> shield_pod;
  bool player{false};
  bool invulnerable{false};
  bool action{false};
  bool attacker_player{false};
  bool selected{false};
};
class herc_damage_effects : public damage_effects {
public:
  virtual void message(int id) = 0;
  virtual void weapon(size_t mount, int16_t before, int16_t after) = 0;
  virtual void remove_shadow(size_t index) = 0;
  virtual void lost_mount(size_t) {}
  virtual void credit(int attacker, bool was_immobile, bool destroyed) = 0;
  virtual void report(bool destroyed) = 0;
  virtual void action() = 0;
  virtual void install(herc_state state) = 0;
  virtual void release_target(int target) = 0;
  virtual void pump() = 0;
};
void update_shield_capacity(herc_health_state &health, damage_table const &table,
                            chassis_profile const &profile, herc_damage_context const &context);
void damage_herc(herc_health_state &health, damage_table const &table, chassis_profile const &profile,
                 herc_damage_context const &context, size_t component, int16_t amount, int attacker,
                 random_state &random, herc_damage_effects &effects);
} // namespace earthsiege2

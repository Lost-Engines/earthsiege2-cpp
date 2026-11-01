#pragma once
#include "simulation/firing.h"
#include "simulation/herc_impact.h"
#include "simulation/mission_scene.h"
#include "simulation/model_rig.h"
#include "simulation/systems.h"
#include <memory>
namespace earthsiege2 {
struct combat_catalog {
  std::vector<weapon_template> weapons;
  std::vector<projectile_type> projectiles;
  model_resource weapon_models;
  explicit combat_catalog(resource_store const &resources);
};
// Per-instance loadout, collision, health, capacitor and trigger state. The
// shared model pose is the source for both hit geometry and muzzle placement.
class herc_combat {
  struct anchor {
    int16_t node{-1};
    vec3<int16_t> centre{};
  };
  combat_catalog const &catalog;
  model_rig rig;
  std::vector<anchor> anchors;
  std::vector<bool> link_flags;
  std::unique_ptr<collision_geometry> collision;
  auto bones() const -> std::vector<model_transform>;

public:
  std::vector<hardpoint> mounts;
  damage_table table;
  herc_health_state health;
  systems_state power;
  herc_impact_state impact;
  std::vector<weapon_state> weapons;
  std::vector<firing_state> firing;
  trigger_state trigger;
  bool collapsed{}, no_salvage{}, ecm_enabled{};
  int16_t travel_speed{};
  herc_combat(resource_store const &resources, combat_catalog const &catalog, scene_actor const &actor,
              model_rig const &rig);
  auto context() const -> herc_damage_context;
  auto profile() const -> chassis_profile const & {
    return *rig.profile;
  }
  auto component_position(size_t index, model_transform const &world) const -> vec3<int32_t>;
  auto hit(projectile_ray const &ray, model_transform const &world) const -> std::optional<component_hit>;
  void squad_condition(std::span<int16_t const, 33> values);
  void damage(size_t component, int16_t amount, int attacker, herc_damage_context context,
              random_state &random, herc_damage_effects &effects);
  void spread_damage(int16_t maximum, int16_t odds, herc_damage_context context, random_state &random,
                     herc_damage_effects &effects);
  void starting_condition(int16_t percent, herc_damage_context context, random_state &random,
                          herc_damage_effects &effects);
  auto toggle_link() -> bool;
  auto linked() const -> std::optional<size_t>;
  void select_next(int direction = 1);
  void converge(int32_t range);
  auto combat_rating() const -> int16_t;
  auto fire(size_t slot, int owner, model_transform const &world) -> std::vector<shot_request>;
  auto shoot(bool pressed, bool unlimited, int owner, model_transform const &world) -> trigger_result;
  auto systems(systems_context const &context, combatant const &self, combatant const *target,
               model_transform const &world, int16_t delta, int32_t clock, random_state &random,
               systems_world &effects) -> std::vector<shot_request>;
};
} // namespace earthsiege2

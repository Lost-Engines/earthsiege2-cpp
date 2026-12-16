#pragma once
#include <functional>
#include "simulation/herc_combat.h"
#include "simulation/hit_delivery.h"
#include "simulation/mission_motion.h"
#include "simulation/object_impact.h"
#include "simulation/sensors.h"
#include "simulation/structure_health.h"
namespace earthsiege2 {
enum class combat_event_kind {
  impact,
  debris,
  fire,
  release_fires,
  message,
  sound,
  shake,
  bump,
  weapon_changed,
  shadow_removed,
  credit,
  report,
  defeat_action,
  engagement,
  state_changed,
  blocked,
  taking_fire,
  sighted,
  model_changed,
  friendly_fire,
  ground_shape,
  sound_stop,
  sound_pitch,
  sound_position,
  squad_message,
  squadmate_downed,
  mount_debris,
  sound_local,
  presentation_random,
  step_kick,
  aircraft_destroyed,
  squad_reply
};
struct combat_event {
  combat_event_kind kind{};
  int actor{-1};
  int other{-1};
  int value{0};
  vec3<int32_t> position{};
  std::optional<model_transform> frame{};
  std::optional<vec3<int16_t>> local{};
  bool play_sound{true};
  bool inherit_velocity{false};
};
class combat_events {
public:
  virtual ~combat_events() = default;
  virtual void emit(combat_event const &event) = 0;
  virtual auto effect_available() const->bool {
    return true;
  }
};
// Joins the original collision, component damage, sensors and weapon systems to
// one persistent mission. Actor ids remain scene indices; all sweeps use original
// pool order. Rendering and motion share the same pose, including hulk swaps.
class mission_combat : public motion_effects, private hit_world, private sensor_world, private systems_world {
  struct body;
  struct callbacks;
  mission_scene &scene;
  std::vector<model_rig> rigs;
  std::vector<structure_type> structures;
  std::vector<std::unique_ptr<body>> bodies;
  std::vector<sensor_unit> units;
  std::vector<size_t> unit_index;
  combat_events &events;
  std::function<model_rig(size_t)> rebuild_model;
  std::optional<size_t> player_id;
  int source{-1};
  int difficulty{1};
  bool unlimited{false};
  bool player_invulnerable{false};
  bool tone_seen{false};
  bool tone_phase{false};
  void notify(combat_event_kind kind, int actor, int other = -1, int value = 0,
              std::optional<vec3<int32_t>> position = {});
  void sync(size_t id);
  auto damage_context(size_t id, int attacker) const->herc_damage_context;
  auto impact_context(size_t id) const->herc_impact_context;
  void component_damage(size_t id, int16_t component, int16_t amount, int attacker);
  auto terrain(projectile_ray const &ray)->std::optional<int32_t> override;
  auto receive(hit_body &body, projectile_ray const &ray, model_transform const &inverse)->int32_t override;
  void engage(int id) override;
  void friendly_warning(int id) override;
  void taking_fire(int id, int owner, int16_t damage) override;
  auto effect_available()->bool override;
  void effect(int16_t id, vec3<int32_t> const &position, int owner) override;
  void blocked(int owner, int obstacle) override;
  void blast_damage(int id, int16_t damage, vec3<int32_t> const &centre, int16_t radius, int owner) override;
  auto clear_ray(vec3<int32_t> const &from, vec3<int32_t> const &to)->bool override;
  void sighted(int observer, int target) override;
  auto line_of_sight(int from, int to)->bool override;
  void tone(int id) override;

public:
  combat_catalog catalog;
  std::vector<std::array<int16_t, 2>> recovered_weapons;
  mission_combat(resource_store const &resources, mission_scene &scene, std::span<model_rig const> rigs,
                 std::span<squad_member const> squad, combat_events &events,
                 std::function<model_rig(size_t)> rebuild_model, bool initialize = true);
  ~mission_combat();
  mission_combat(mission_combat const &) = delete;
  auto operator=(mission_combat const &)->mission_combat & = delete;
  auto player() const->std::optional<size_t> {
    return player_id;
  }
  auto herc(size_t id)->herc_combat *;
  auto herc(size_t id) const->herc_combat const *;
  auto structure(size_t id) const->structure_health const *;
  auto unit(size_t id)->sensor_unit &;
  auto unit(size_t id) const->sensor_unit const &;
  auto model(size_t id) const->model_rig const & {
    return rigs.at(id);
  }
  auto world(size_t id) const->model_transform;
  auto target_point(size_t id) const->vec3<int32_t>;
  void initialize_conditions(std::span<squad_member const> squad);
  auto anchor(size_t id, size_t component) const->component_anchor;
  auto component_frame(size_t id, size_t component) const->model_transform;
  auto component_point(size_t id, size_t component)->vec3<int32_t>;
  auto rocket_components(size_t id)->std::vector<rocket_component>;
  auto overall_damage(size_t id) const->int;
  auto snapshot() const->std::vector<hit_body>;
  void refresh();
  void settings(int level, bool infinite_ammunition, bool player_invulnerable = false);
  void select_target(size_t id, int target);
  void tick_detection(int16_t delta);
  void share(size_t observer, size_t target);
  auto ordered_units() const->std::span<sensor_unit const> {
    return units;
  }
  auto tick_systems(size_t id, int16_t delta, int32_t clock,
                    std::function<void(std::span<shot_request const>)> const &deliver = {})
->std::vector<shot_request>;
  void airframe_contact(size_t actor, int16_t component, vec3<int32_t> const &position, int16_t armour,
                        int16_t shield);
  void tick_building(size_t id, int16_t delta, int detail = 2, bool idle = true);
  void seek_building(size_t id, int sequence, uint16_t fraction);
  void pose_building(size_t id);
  auto ray(projectile_ray shot, int excluded = -1)->int32_t;
  auto explosion(vec3<int32_t> const &position, int32_t radius, int16_t damage, int owner, int excluded = -1)
->bool;
  void detonate_rammer(size_t actor);
  void bump(size_t actor) override;
  void blast(size_t actor, int16_t damage, vec3<int32_t> const &centre, int16_t radius, int owner) override;
  void damage(size_t actor, int16_t component, int16_t amount) override;
  // The original developer selector can exceed the viewed object's component array.
  auto developer_damage(size_t actor, int16_t component, int16_t amount, int attacker)->bool;
  void spread_damage(size_t actor, int16_t maximum, int16_t odds) override;
  void local_sound(size_t actor, int id) override;
  void sound(size_t actor, int id, vec3<int32_t> const &position) override;
  void shake(size_t actor, int value) override;
  void step_kick(size_t actor) override;
};
} // namespace earthsiege2

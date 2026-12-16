#pragma once
#include "simulation/mission_ordnance.h"
#include "simulation/mission_rules.h"
#include "simulation/squad_commands.h"
#include "simulation/tactics.h"
#include "simulation/torso.h"
namespace earthsiege2 {
struct herc_ai_scratch {
  int32_t decision{0};
  int32_t flee_timer{0};
  int32_t skirt_timer{0};
  int32_t skirt_range{0};
  int watched{-1};
  int threat{-1};
  tactical_state tactics;
  bool flee_left{false};
  bool skirt_started{false};
  bool skirt_left{false};
  bool ram_phase{false};
  int16_t skirt_saved{-1};
  int16_t skirt_los{0};
  int16_t ram_timer{0};
};
struct mission_herc_state : squad_command_state {
  herc_policy_state policy;
  herc_ai_scratch scratch;
  std::unique_ptr<torso_controller> torso;
  vec3<int32_t> skirt_point{};
  bool radar_order{false};
  bool suppress_think{false};
  bool selection_suppressed{false};
  bool blocked{false};
  bool bumped{false};
  int16_t cruise{0};
  int16_t damage_window{0};
  int latched_weapon{-1};
};
class mission_herc_ai : private squad_command_world {
  mission_scene &scene;
  mission_combat &combat;
  mission_motion &motion;
  mission_rules &rules;
  mission_ordnance &ordnance;
  combat_events &events;
  std::vector<mission_herc_state> states;
  std::vector<size_t> ids;
  std::vector<structure_type> structures;
  uint16_t jitter{0};
  std::vector<bool> reported_contacts;
  int16_t sighting_delay{0};
  int16_t delta{81};
  int difficulty{1};
  auto actors() const->std::span<size_t const> override {
    return ids;
  }
  auto members(size_t id) const->std::span<size_t const> override;
  auto unit(size_t id)->combatant & override {
    return combat.unit(id);
  }
  auto policy(size_t id)->herc_policy_state & override {
    return states.at(id).policy;
  }
  auto health(size_t id) const->policy_health override;
  auto squad_state(size_t id)->squad_command_state & override {
    return states.at(id);
  }
  auto guarded_unit(size_t id)->int override;
  auto player_selection() const->int override;
  void select(size_t id, int target) override;
  void ordered(size_t id, int target) override;
  auto acquire(size_t id, int16_t mask, int16_t cone)->int override;
  auto goal(size_t id)->vec3<int32_t> override;
  auto defence(size_t id, vec3<int32_t> const &post)->int override;
  void contact(size_t id, int target) override;
  void message(size_t id, int value) override;
  void reply(size_t id, int value) override;
  void pull(size_t id);
  void publish(size_t id);
  auto navigation(size_t id)->navigation_unit;
  void drive(size_t id, steering_command const &command);
  void centre(size_t id);
  void route_step(size_t id);
  void formation_step(size_t id);
  void navigate_step(size_t id);
  void radar_mode(size_t id);
  void watch_step(size_t id);
  auto tier(size_t id) const->int16_t;
  auto tactics(size_t id) const->tactical_unit;
  auto think(size_t id)->bool;
  auto flee(size_t id)->bool;
  void skirt(size_t id);
  void ram(size_t id);
  void move(size_t id);
  auto blocked_ray(size_t id) const->int16_t;
  void aim(size_t id, int target, int16_t aspect);
  auto track(size_t id, vec3<int32_t> const &point)->vec2<int16_t>;

public:
  // Installed by the world after constructing the shared aircraft adapter.
  std::function<void(size_t, int16_t)> flying_move;
  std::function<int16_t(size_t)> target_speed;
  auto state_jitter()->uint16_t & {
    return jitter;
  }
  mission_herc_ai(resource_store const &resources, mission_script const &script, mission_scene &scene,
                  mission_combat &combat, mission_motion &motion, mission_rules &rules,
                  mission_ordnance &ordnance, combat_events &events);
  auto state(size_t id)->mission_herc_state & {
    return states.at(id);
  }
  auto state(size_t id) const->mission_herc_state const & {
    return states.at(id);
  }
  auto send_command(size_t recipient, squad_command const &order, int prior_reply = 0)->bool;
  auto broadcast_command(int16_t verb)->bool;
  void settings(int level);
  void install(size_t id, herc_state state) override;
  void initial(size_t id) override;
  void reassess(size_t id) override;
  void handle(combat_event const &event);
  void orders_changed(size_t group);
  void tick(size_t id, int16_t delta);
  void systems(size_t id, int16_t delta);
};
} // namespace earthsiege2

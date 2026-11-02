#pragma once
#include "simulation/mission_aircraft.h"
#include "simulation/developer_controls.h"
#include "simulation/mission_drop_pods.h"
#include "simulation/mission_effects.h"
#include "simulation/mission_herc_ai.h"
#include "simulation/mission_pilot.h"
#include "simulation/mission_results.h"
#include "simulation/mission_structures.h"
#include "simulation/mission_tick.h"
#include "simulation/targeting_pod.h"
namespace earthsiege2 {
// Owns the live state. A window and a deterministic replay use the same driver.
class mission_runtime : private mission_tick_driver, private combat_events, private mission_rule_events {
  mission_scene &scene;
  std::unique_ptr<mission_combat> combat_;
  std::unique_ptr<mission_effects> effects_;
  std::unique_ptr<mission_motion> motion_;
  std::unique_ptr<mission_rules> rules_;
  std::unique_ptr<mission_ordnance> ordnance_;
  std::unique_ptr<mission_drop_pods> pods_;
  std::unique_ptr<mission_herc_ai> hercs_;
  std::unique_ptr<mission_aircraft> aircraft_;
  std::unique_ptr<mission_pilot> pilot_;
  std::unique_ptr<mission_structures> buildings_;
  std::array<std::vector<size_t>, 2> pools;
  std::vector<structure_type> structures;
  pilot_controls controls;
  rocket_input missile_input;
  targeting_pod component_lock;
  int component_target{-1};
  std::optional<int> selected_component;
  vec3<int32_t> target_aim{};
  void synchronize_component_target();
  int difficulty{1};
  bool unlimited{}, player_invulnerable{}, finished{};
  int32_t clock{}, death_countdown{-1};
  uint64_t ticks{};
  std::optional<uint64_t> prepared_tick;
  std::optional<int> cockpit_selection;
  int shortlist_head{-1};
  developer_state developer_;
  model_transform camera_;
  std::vector<combat_event> notices;
  auto input() -> int16_t override;
  auto oldest(actor_pool pool) -> std::optional<size_t> override;
  auto newer(actor_pool pool, size_t id) -> std::optional<size_t> override;
  auto effect(actor_pool pool, size_t id) -> bool override;
  void defer_remove(actor_pool pool, size_t id) override;
  auto groups() const -> size_t override;
  auto waiting(size_t group) const -> bool override;
  auto group_of(actor_pool pool, size_t id) const -> size_t override;
  void structure(size_t id) override;
  void deploy(size_t group) override;
  void orders(size_t group) override;
  auto player_input(mission_tick_state &state) -> bool override;
  void action_timers() override;
  void actions() override;
  void view() override;
  void detection() override;
  void systems(size_t id) override;
  auto dead(size_t id) const -> bool override;
  auto status() -> int override;
  void outnumbered_damage() override;
  auto death_camera() -> bool override;
  auto alert(int status) -> int override;
  void emit(combat_event const &e) override;
  auto effect_available() const -> bool override;
  void mission_message(int id, bool command) override;
  void order_changed(size_t group) override;
  void launch_drop_pod(size_t group, vec3<int32_t> const &point) override;

public:
  mission_tick_state timing;
  std::array<int16_t, 1000> flags{};
  std::function<int(int)> show_alert;
  std::function<void()> player_commands;
  // Return true when the primary command leaves the mission, before control laws.
  std::function<bool(pilot_controls &)> primary_command;
  int final_status{-1};
  int effects_detail{2}, herc_detail{4};
  bool cockpit_visible{true};
  mission_runtime(resource_store const &resources, mission_script const &script, mission_scene &scene,
                  std::span<model_rig const> rigs, std::span<squad_member const> squad,
                  std::span<int16_t const, 1000> flags, std::function<model_rig(size_t)> rebuild_model);
  ~mission_runtime();
  void settings(int level, bool infinite_ammunition = false, bool throttle_lever = false);
  auto step(pilot_controls const &input, int16_t delta = 81) -> bool;
  void prepare_draw();
  void select_player_target(int target);
  void choose_player_target(bool nearest = false);
  auto developer_command(int key, bool enabled, size_t viewed, bool recording = false) -> bool;
  void cycle_target_component();
  auto target_component() const -> std::optional<int>;
  auto target_point() const -> vec3<int32_t>;
  auto results() -> mission_results;
  auto player() const -> size_t override;
  auto camera() const -> model_transform const & {
    return camera_;
  }
  auto tick_count() const -> uint64_t {
    return ticks;
  }
  auto missile_driving() const -> bool {
    return missile_input.driving;
  }
  auto elapsed() const -> int32_t {
    return clock;
  }
  auto take_events() -> std::vector<combat_event>;
  void computer_message(int id) {
    mission_message(id, false);
  }
  auto combat() -> mission_combat & {
    return *combat_;
  }
  auto motion() -> mission_motion & {
    return *motion_;
  }
  auto rules() -> mission_rules & {
    return *rules_;
  }
  auto ordnance() -> mission_ordnance & {
    return *ordnance_;
  }
  auto effects() -> mission_effects & {
    return *effects_;
  }
  auto buildings() -> mission_structures & {
    return *buildings_;
  }
  auto pods() -> mission_drop_pods & {
    return *pods_;
  }
  auto ai() -> mission_herc_ai & {
    return *hercs_;
  }
  auto aircraft() -> mission_aircraft & {
    return *aircraft_;
  }
  auto pilot() -> mission_pilot & {
    return *pilot_;
  }
};
} // namespace earthsiege2

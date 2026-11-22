#pragma once
#include "simulation/mission_combat.h"
#include "simulation/mission_logic.h"
namespace earthsiege2 {
class mission_rule_events {
public:
  virtual ~mission_rule_events() = default;
  virtual void mission_message(int id, bool command) = 0;
  virtual void order_changed(size_t group) = 0;
  virtual void launch_drop_pod(size_t group, vec3<int32_t> const &target) = 0;
};
struct mission_group_state {
  size_t order{0};
  int16_t cursor{0};
  std::array<bool, 10> completed{};
  bool pod_launched{false};
};
class mission_rules {
  mission_script const &script;
  mission_scene &scene;
  mission_combat &combat;
  mission_motion &motion;
  std::span<int16_t, 1000> flags;
  mission_rule_events &events;
  struct action_state {
    bool activated{false};
  };
  std::vector<action_state> actions;
  std::vector<int32_t> timers;
  std::vector<mission_group_state> group_states;
  std::vector<objective_state> objective_states;
  std::vector<std::vector<vec3<int32_t>>> routes;
  std::vector<std::vector<vec3<int32_t>>> herc_formations;
  std::vector<std::vector<vec3<int32_t>>> flyer_formations;
  std::vector<base_formation> base_formations;
  std::array<std::vector<int>, 3> rosters;
  int32_t min_x{INT32_MAX};
  int32_t min_y{INT32_MAX};
  int32_t max_x{INT32_MIN};
  int32_t max_y{INT32_MIN};
  int16_t poll_interval{0};
  int16_t alert_delay{0};
  int16_t message_lockout{0};
  // The original starts both message-history values at -1, including when
  // the squad spawns exactly on the strict mission-box boundary.
  int16_t announced_status{-1};
  int16_t held_status{-1};
  int16_t alert_status{-1};
  int16_t current_status{-1};
  int first_outstanding{-1};
  bool alert_armed{false};
  player_objective_state player_objectives;
  auto actor_record(size_t actor) const->mission_record const *;
  auto action_for(size_t actor, bool defeat) const->int;
  auto trigger(size_t action, vec3<int32_t> const &position)->bool;
  auto trigger_group(size_t action, size_t group)->bool;
  auto subject_condition(size_t group) const->int;
  auto order_complete(size_t group) const->bool;
  auto objective(mission_record const &record) const->std::optional<bool>;
  auto deployment_point(int32_t distance, int16_t bearing, bool avoid_objects) const->vec3<int32_t>;
  void refresh_orders(size_t group);

public:
  auto player_state() const->player_objective_state const & {
    return player_objectives;
  }
  void tick_player(size_t actor, int16_t delta);
  mission_rules(resource_store const &resources, mission_script const &script, mission_scene &scene,
                mission_combat &combat, mission_motion &motion, std::span<int16_t, 1000> counters,
                mission_rule_events &events);
  auto actor(int kind, int ref) const->int;
  auto group(size_t id)->mission_group_state & {
    return group_states.at(id);
  }
  auto group(size_t id) const->mission_group_state const & {
    return group_states.at(id);
  }
  auto order(size_t group) const->mission_record const *;
  auto order_target(size_t group) const->int;
  auto is_order_target(size_t group, size_t actor) const->bool;
  auto order_position(size_t group) const->std::optional<vec3<int32_t>>;
  auto route(size_t group) const->std::span<vec3<int32_t> const>;
  auto waypoint(size_t group, int index) const->std::optional<vec3<int32_t>>;
  void advance_route(size_t group);
  auto route_completed(size_t group, int ref) const->bool;
  auto formation_offset(size_t actor) const->vec3<int32_t>;
  auto neutralised(size_t actor) const->bool;
  auto out_of_action(size_t actor) const->bool;
  auto group_condition(size_t group) const->int;
  auto clear_of_threats(size_t actor) const->bool;
  auto group_clear(size_t group) const->bool;
  auto outside_box(size_t actor, int margin = 0) const->bool;
  auto activated(int action) const->bool;
  void activate(int action);
  void handle(combat_event const &event);
  void tick_timers(int16_t delta);
  void tick_actions();
  void tick_orders(size_t group);
  void tick_deployment(size_t group);
  void place_group(size_t group, vec3<int32_t> const &point, int16_t leader_heading);
  void deploy(size_t group);
  void land_group(size_t group, vec3<int32_t> const &point);
  auto evaluate_objectives()->objective_result;
  auto evaluate(int16_t delta, bool quiet = false)->int16_t;
  auto poll(int16_t delta)->int16_t;
  auto query()->int16_t;
  void defer_poll(int16_t minimum);
  auto status() const->int16_t {
    return current_status;
  }
  auto outstanding() const->int {
    return first_outstanding;
  }
  auto objectives() const->std::span<objective_state const> {
    return objective_states;
  }
};
} // namespace earthsiege2

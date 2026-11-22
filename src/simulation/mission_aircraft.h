#pragma once
#include "simulation/aircraft_motion.h"
#include "simulation/flyer_control.h"
#include "simulation/mission_ordnance.h"
#include "simulation/mission_rules.h"
namespace earthsiege2 {
struct mission_aircraft_state {
  std::unique_ptr<flight_controller> flight;
  aircraft_status status;
  flyer_controls controls;
  behaviour brain;
  int16_t sweep{0};
  bool suppressed{false};
};
// Both airframe classes share physics, but retain separate movement, damage and AI.
class mission_aircraft {
  struct callbacks;
  mission_scene &scene;
  mission_combat &combat;
  mission_rules &rules;
  mission_ordnance &ordnance;
  combat_events &events;
  uint16_t &jitter;
  std::vector<mission_aircraft_state> states;
  vec3<int32_t> listener{};
  int16_t delta{81};
  bool lever{false};
  void pull(size_t id);
  void publish(size_t id);
  void select(size_t id);
  auto leader(size_t id) const->std::optional<size_t>;
  void engage(size_t id, int target);
  void follow(size_t id);
  auto think(size_t id)->bool;
  auto target(size_t id) const->flyer_target;

public:
  mission_aircraft(resource_store const &resources, mission_scene &scene, mission_combat &combat,
                   mission_rules &rules, mission_ordnance &ordnance, combat_events &events, uint16_t &jitter);
  auto state(size_t id)->mission_aircraft_state & {
    return states.at(id);
  }
  auto flies(size_t id) const->bool {
    return bool(states.at(id).flight);
  }
  void settings(bool throttle_lever) {
    lever = throttle_lever;
  }
  void camera(vec3<int32_t> position) {
    listener = position;
  }
  void install(size_t id, aircraft_state state);
  void killed(size_t id);
  void orders_changed(size_t group);
  void move(size_t id, int16_t delta);
  void control(size_t id, std::array<int32_t, 4> const &axes, int16_t delta);
  void tick(size_t id, int16_t delta);
};
} // namespace earthsiege2

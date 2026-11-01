#pragma once
#include "simulation/ground_vehicle.h"
#include "simulation/mission_ordnance.h"
#include "simulation/mission_rules.h"
#include "simulation/structure_weapons.h"
namespace earthsiege2 {
class mission_structures {
  struct callbacks;
  mission_scene &scene;
  mission_combat &combat;
  mission_motion &motion;
  mission_rules &rules;
  mission_ordnance &ordnance;
  std::vector<structure_type> types;
  std::vector<transport_weapon> weapons;
  std::vector<tower_state> towers;
  std::vector<transport_state> transports;
  std::vector<ground_vehicle_state> vehicles;
  void move(size_t actor, int16_t delta);

public:
  int effects_detail{2};
  std::function<int16_t(size_t)> target_speed;
  mission_structures(resource_store const &resources, mission_scene &scene, mission_combat &combat,
                     mission_motion &motion, mission_rules &rules, mission_ordnance &ordnance);
  void tick(size_t actor, int16_t delta);
  auto vehicle(size_t id) const -> ground_vehicle_state const & {
    return vehicles.at(id);
  }
  auto tower(size_t id) const -> tower_state const & {
    return towers.at(id);
  }
  auto transport(size_t id) const -> transport_state const & {
    return transports.at(id);
  }
};
} // namespace earthsiege2

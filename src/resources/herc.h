#pragma once
#include <array>
#include <string>
#include "resources/model.h"

namespace earthsiege2 {

struct hardpoint {
  int16_t part{}, pitch_node{}, yaw_node{};
  uint8_t mounting{}, chain{};
  std::array<int16_t, 4> retained{};
  vec3<int16_t> offset{};
  int8_t link{};
  uint8_t slot{};
  int16_t tail{};
};

struct damage_piece {
  int16_t armour{};
  int8_t debris{}, sequence{}, parent{};
  uint8_t flags{};
  std::vector<vec2<int16_t>> dependents;
};

struct collision_cluster {
  int16_t component{};
  std::vector<std::array<int16_t, 4>> spheres;
};

struct weapon_template {
  damage_piece damage;
  collision_cluster collision;
  std::array<int16_t, 4> models{};
  int16_t internal_max{};
  int32_t minimum_range{}, range{};
  int16_t ai_shot_cost{}, energy_low{}, shot_cost{}, magazine{}, barrels{}, projectile{};
  vec3<int16_t> muzzle{}, side{};
  int16_t refire{}, combat_value{}, damage_icon{};
};

struct loadout_slot {
  int16_t slot{}, weapon{}, condition{}, ammo{};
};

struct loadout {
  int16_t chassis{}, condition{}, build_missions{};
  std::vector<loadout_slot> slots;
};

struct chassis_profile {
  std::array<uint8_t, 216> raw{};
  std::string name;
  std::vector<int8_t> lod_parts;
  int16_t texture_group{};
  auto field(size_t offset) const->int16_t;
};

auto read_hardpoints(bytes source)->std::vector<hardpoint>;
auto read_weapon_templates(bytes source)->std::vector<weapon_template>;
auto read_loadout(bytes source)->loadout;
auto read_chassis_profile(bytes source)->chassis_profile;

} // namespace earthsiege2

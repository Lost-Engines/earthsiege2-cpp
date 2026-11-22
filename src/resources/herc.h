#pragma once
#include <array>
#include <string>
#include "resources/model.h"

namespace earthsiege2 {

struct hardpoint {
  int16_t part{0};
  int16_t pitch_node{0};
  int16_t yaw_node{0};
  uint8_t mounting{0};
  uint8_t chain{0};
  std::array<int16_t, 4> retained{};
  vec3<int16_t> offset{};
  int8_t link{0};
  uint8_t slot{0};
  int16_t tail{0};
};

struct damage_piece {
  int16_t armour{0};
  int8_t debris{0};
  int8_t sequence{0};
  int8_t parent{0};
  uint8_t flags{0};
  std::vector<vec2<int16_t>> dependents;
};

struct collision_cluster {
  int16_t component{0};
  std::vector<std::array<int16_t, 4>> spheres;
};

struct weapon_template {
  damage_piece damage;
  collision_cluster collision;
  std::array<int16_t, 4> models{};
  int16_t internal_max{0};
  int32_t minimum_range{0};
  int32_t range{0};
  int16_t ai_shot_cost{0};
  int16_t energy_low{0};
  int16_t shot_cost{0};
  int16_t magazine{0};
  int16_t barrels{0};
  int16_t projectile{0};
  vec3<int16_t> muzzle{};
  vec3<int16_t> side{};
  int16_t refire{0};
  int16_t combat_value{0};
  int16_t damage_icon{0};
};

struct loadout_slot {
  int16_t slot{0};
  int16_t weapon{0};
  int16_t condition{0};
  int16_t ammo{0};
};

struct loadout {
  int16_t chassis{0};
  int16_t condition{0};
  int16_t build_missions{0};
  std::vector<loadout_slot> slots;
};

struct chassis_profile {
  std::array<uint8_t, 216> raw{};
  std::string name;
  std::vector<int8_t> lod_parts;
  int16_t texture_group{0};
  auto field(size_t offset) const->int16_t;
};

auto read_hardpoints(bytes source)->std::vector<hardpoint>;
auto read_weapon_templates(bytes source)->std::vector<weapon_template>;
auto read_loadout(bytes source)->loadout;
auto read_chassis_profile(bytes source)->chassis_profile;

} // namespace earthsiege2

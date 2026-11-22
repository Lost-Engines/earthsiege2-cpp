#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct projectile_type {
  int16_t type{0};
  int16_t subtype{0};
  int16_t shield_damage{0};
  int16_t armour_damage{0};
  int16_t splash{0};
  int16_t speed{0};
  std::array<int16_t, 4> shield_effects{};
  std::array<int16_t, 4> ground_effects{};
  std::array<int16_t, 4> armour_effects{};
};
struct beam_type {
  int16_t half_width{0};
  int16_t colour{0};
  int16_t frame{0};
};
auto read_beam_types(bytes source)->std::vector<beam_type>;
struct bullet_type {
  int16_t shape{0};
  int16_t lifetime{0};
  int16_t clip_radius{0};
  int16_t interval{0};
  int16_t fire_sound{0};
  int16_t scatter{0};
  int16_t lifetime_rate{0};
};
struct rocket_type {
  int16_t shape{0};
  int16_t lifetime{0};
  int16_t acceleration{0};
  int16_t slack{0};
  int16_t interval{0};
  int16_t sequence{0};
  int16_t fire_sound{0};
};
auto read_bullet_types(bytes source)->std::vector<bullet_type>;
auto read_rocket_types(bytes source)->std::vector<rocket_type>;
auto find_projectile(std::span<projectile_type const> types, int16_t kind, int16_t subtype)->int16_t;
auto read_projectile_types(bytes source)->std::vector<projectile_type>;
} // namespace earthsiege2

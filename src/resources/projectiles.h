#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct projectile_type {
  int16_t type{}, subtype{}, shield_damage{}, armour_damage{}, splash{}, speed{};
  std::array<int16_t, 4> shield_effects{}, ground_effects{}, armour_effects{};
};
struct beam_type {
  int16_t half_width{}, colour{}, frame{};
};
auto read_beam_types(bytes source) -> std::vector<beam_type>;
struct bullet_type {
  int16_t shape{}, lifetime{}, clip_radius{}, interval{}, fire_sound{}, scatter{}, lifetime_rate{};
};
struct rocket_type {
  int16_t shape{}, lifetime{}, acceleration{}, slack{}, interval{}, sequence{}, fire_sound{};
};
auto read_bullet_types(bytes source) -> std::vector<bullet_type>;
auto read_rocket_types(bytes source) -> std::vector<rocket_type>;
auto find_projectile(std::span<projectile_type const> types, int16_t kind, int16_t subtype) -> int16_t;
auto read_projectile_types(bytes source) -> std::vector<projectile_type>;
} // namespace earthsiege2

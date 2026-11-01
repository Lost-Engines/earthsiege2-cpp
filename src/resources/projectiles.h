#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct projectile_type {
  int16_t type{}, subtype{}, shield_damage{}, armour_damage{}, splash{}, speed{};
  std::array<int16_t, 4> shield_effects{}, ground_effects{}, armour_effects{};
};
auto read_projectile_types(bytes source) -> std::vector<projectile_type>;
} // namespace earthsiege2

#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct explosion_shape {
  int16_t sequence{}, bank{};
};
struct explosion_type {
  int16_t shape{}, interval{}, ground_shape{}, light_mode{};
  std::array<int16_t, 12> intensity{};
  int32_t radius{};
  int16_t sound{}, render_class_flag{};
};
struct explosion_catalog {
  std::vector<explosion_shape> shapes;
  std::vector<explosion_type> types;
  // Long flipbooks deliberately continue into the following record fields.
  auto ramp_word(size_t type, size_t frame) const -> int16_t;
};
struct debris_piece {
  int16_t shape{}, weight{}, child_group{}, death_effect{};
  int32_t orientation{}, bearing{};
  int16_t mass{};
};
struct debris_group {
  int16_t throw_count{};
  std::vector<debris_piece> pieces;
};
auto read_explosion_catalog(bytes source) -> explosion_catalog;
auto read_debris_groups(bytes source) -> std::vector<debris_group>;
auto read_fire_banks(bytes source) -> std::vector<uint8_t>;
} // namespace earthsiege2

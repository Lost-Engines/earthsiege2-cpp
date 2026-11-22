#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct explosion_shape {
  int16_t sequence{0};
  int16_t bank{0};
};
struct explosion_type {
  int16_t shape{0};
  int16_t interval{0};
  int16_t ground_shape{0};
  int16_t light_mode{0};
  std::array<int16_t, 12> intensity{};
  int32_t radius{0};
  int16_t sound{0};
  int16_t render_class_flag{0};
};
struct explosion_catalog {
  std::vector<explosion_shape> shapes;
  std::vector<explosion_type> types;
  // Long flipbooks deliberately continue into the following record fields.
  auto ramp_word(size_t type, size_t frame) const->int16_t;
};
struct debris_piece {
  int16_t shape{0};
  int16_t weight{0};
  int16_t child_group{0};
  int16_t death_effect{0};
  int32_t orientation{0};
  int32_t bearing{0};
  int16_t mass{0};
};
struct debris_group {
  int16_t throw_count{0};
  std::vector<debris_piece> pieces;
};
auto read_explosion_catalog(bytes source)->explosion_catalog;
auto read_debris_groups(bytes source)->std::vector<debris_group>;
auto read_fire_banks(bytes source)->std::vector<uint8_t>;
} // namespace earthsiege2

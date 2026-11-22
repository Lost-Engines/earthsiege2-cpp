#pragma once
#include <string>
#include "resources/model.h"

namespace earthsiege2 {

struct world_settings {
  std::array<int16_t, 8> sky{};
  std::array<int16_t, 6> fields{};
  std::array<std::vector<int32_t>, 2> distance_bands;
  int16_t ramp_rows{}, ramp_columns{}, retained{};
  std::vector<vec2<int16_t>> first_ranges, last_ranges;
  std::array<vec2<int16_t>, 2> blend{};
  std::array<int16_t, 2> tail_words{};
  std::array<int32_t, 2> tail_longs{};
  std::array<std::string, 5> names;
};

struct terrain_material {
  int32_t frame{}, block_shift{};
};

struct material_table {
  std::vector<terrain_material> materials;
  std::vector<vec3<int32_t>> trailer;
};

struct base_formation {
  struct member { int32_t x{}, y{}; int16_t heading{}; };
  std::vector<member> members;
  int32_t material{};
  vec2<int32_t> anchor{};
  uint32_t dimension{};
  std::vector<uint8_t> mask;
};

auto read_world_settings(bytes source)->world_settings;
auto read_material_table(bytes source)->material_table;
auto read_base_formations(bytes source)->std::vector<base_formation>;

} // namespace earthsiege2

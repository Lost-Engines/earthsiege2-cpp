#pragma once
#include <string>
#include "resources/model.h"

namespace earthsiege2 {

struct world_settings {
  std::array<int16_t, 8> sky{};
  std::array<int16_t, 6> fields{};
  std::array<std::vector<int32_t>, 2> distance_bands;
  int16_t ramp_rows{0};
  int16_t ramp_columns{0};
  int16_t retained{0};
  std::vector<vec2<int16_t>> first_ranges;
  std::vector<vec2<int16_t>> last_ranges;
  std::array<vec2<int16_t>, 2> blend{};
  std::array<int16_t, 2> tail_words{};
  std::array<int32_t, 2> tail_longs{};
  std::array<std::string, 5> names;
};

struct terrain_material {
  int32_t frame{0};
  int32_t block_shift{0};
};

struct material_table {
  std::vector<terrain_material> materials;
  std::vector<vec3<int32_t>> trailer;
};

struct base_formation {
  struct member {
    int32_t x{0};
    int32_t y{0};
    int16_t heading{0};
  };
  std::vector<member> members;
  int32_t material{0};
  vec2<int32_t> anchor{};
  uint32_t dimension{0};
  std::vector<uint8_t> mask;
};

auto read_world_settings(bytes source)->world_settings;
auto read_material_table(bytes source)->material_table;
auto read_base_formations(bytes source)->std::vector<base_formation>;

} // namespace earthsiege2

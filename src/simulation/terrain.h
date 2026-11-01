#pragma once
#include "resources/artwork.h"
#include "resources/world.h"
#include "simulation/random_state.h"

namespace earthsiege2 {

struct terrain_cell {
  uint8_t height{};
  vec3<int16_t> near_normal{0, 0, 2048}, far_normal{0, 0, 2048};
  uint8_t near_shade{}, far_shade{}, diagonal{}, material{};
};

class terrain {
  unsigned int columns{}, rows{}, shift{};
  int32_t scale{}, highest{};
  vec2<int32_t> declared{};
  std::vector<terrain_cell> cells;
  std::vector<uint8_t> marks;

public:
  terrain(bytes header, bitmap const &heights, std::span<terrain_material const> materials,
          random_state &random);
  void rebuild_surfaces();
  void mark_footprint(vec2<int32_t> const &position, int16_t radius);
  void paint_pad(vec2<int32_t> const &position, base_formation const &formation,
                 std::span<terrain_material const> materials);
  void flatten();
  auto width() const -> unsigned int;
  auto height() const -> unsigned int;
  auto cell_shift() const -> unsigned int;
  auto height_scale() const -> int32_t;
  auto highest_height() const -> int32_t;
  auto valid(int x, int y) const -> bool;
  auto cell(unsigned int x, unsigned int y) const -> terrain_cell const &;
  auto surface_data() const -> std::span<terrain_cell const>;
  auto footprint_marks() const -> bytes;
  auto blocks_movement_at(int32_t x, int32_t y) const -> bool;
  auto normal_at(int32_t x, int32_t y) const -> std::optional<vec3<int16_t>>;
  auto ray(vec3<int32_t> const &start, vec3<int32_t> const &end, bool slope_probe = false) const
      -> std::optional<vec3<int32_t>>;
  auto height_at(int32_t x, int32_t y) const -> int32_t;
};

} // namespace earthsiege2

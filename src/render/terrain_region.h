#pragma once
#include "render/projection.h"
#include "render/framebuffer.h"

namespace earthsiege2 {

struct terrain_region {
  bool visible{};
  int32_t radius{};
  std::vector<vec2<int32_t>> polygon;
  vec3<int32_t> origin{}, step_x{}, step_y{};
  void update(unsigned int columns, unsigned int rows, unsigned int cell_shift, int32_t highest,
              vec3<int32_t> const &position, vec3<int16_t> const &angles,
              camera_projection const &projection, rectangle bounds, unsigned int detail);
};

auto terrain_cell_order(std::span<vec2<int32_t> const> polygon, vec2<int32_t> const &centre, bool by_column)->std::vector<vec2<int32_t>>;

} // namespace earthsiege2

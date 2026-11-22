#pragma once
#include <array>
#include <vector>
#include "render/framebuffer.h"
#include "resources/model.h"

namespace earthsiege2 {
struct palette_band {
  std::array<vec2<int32_t>, 4> points{};
  uint8_t vertex_count{0};
  uint8_t colour{0};
};
auto split_gouraud_triangle(std::array<vec2<int32_t>, 3> const &points, std::array<uint8_t, 3> colours)->std::vector<palette_band>;
void draw_gouraud_triangle(framebuffer &target, std::array<vec2<int32_t>, 3> const &points, std::array<uint8_t, 3> colours, rectangle bounds);
} // namespace earthsiege2

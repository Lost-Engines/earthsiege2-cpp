#pragma once
#include <array>
#include <span>
#include <vector>
#include "render/framebuffer.h"
#include "resources/model.h"

namespace earthsiege2 {

/// Native x/y, depth, u/q, v/q, reciprocal depth and palette-intensity fields.
using texture_vertex = std::array<int32_t, 7>;
using texture_edge = std::array<int32_t, 10>;
using texture_span = std::array<texture_edge, 2>;

struct texture_workspace {
  std::vector<texture_span> rows;
};

struct texture_view {
  unsigned int shift{8};
  int32_t near_distance{256};
  vec2<int32_t> centre{160, 120};
  rectangle bounds{0, 0, 319, 239};
};

struct texture_style {
  int mode{1};
  uint8_t shade{128};
  bool transparent{false};
  bool quadratic{false};
};

auto clip_texture(std::span<texture_vertex const> vertices, rectangle bounds)->std::vector<texture_vertex>;
auto project_texture(std::span<vec3<int32_t> const> points, std::span<vec2<int32_t> const> uv,
                     std::span<uint8_t const> shades, texture_view const &view, int mode, bool perspective)->std::vector<texture_vertex>;
void draw_linear_texture(framebuffer &target, std::span<texture_vertex const> vertices,
                         bytes page, bytes remap, rectangle bounds, texture_style style, texture_workspace &workspace);
void draw_perspective_texture(framebuffer &target, std::span<texture_vertex const> vertices,
                              bytes page, bytes remap, rectangle bounds, texture_style style, texture_workspace &workspace);

} // namespace earthsiege2

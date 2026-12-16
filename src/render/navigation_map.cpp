#include "navigation_map.h"
#include <algorithm>
#include <limits>
#include "render/gouraud_raster.h"
#include "render/ui_primitives.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto mission_map_bounds(mission_script const &script)->rectangle {
  auto count = script.table(mission_block::points).size();
  if(!count) {
    throw std::runtime_error{"mission map has no coordinates"};
  }
  auto p = script.point(0);
  rectangle bounds{p[0], p[1], p[0], p[1]};
  for(size_t i{1}; i < count; ++i) {
    p = script.point(i);
    bounds.left = std::min(bounds.left, p[0]);
    bounds.top = std::min(bounds.top, p[1]);
    bounds.right = std::max(bounds.right, p[0]);
    bounds.bottom = std::max(bounds.bottom, p[1]);
  }
  return bounds;
}
auto build_navigation_map(unsigned width, unsigned shift, bytes heights, rectangle bounds)->bitmap {
  if(width == 0 || heights.size() != size_t(width) * width || shift > 24) {
    throw std::invalid_argument{"invalid map height grid"};
  }
  int x0 = (bounds.left - 60000) >> shift;
  int y0 = (bounds.top - 60000) >> shift;
  int x1 = (bounds.right + 60000) >> shift;
  int y1 = (bounds.bottom + 60000) >> shift;
  int columns = x1 - x0 + 1;
  int rows = y1 - y0 + 1;
  if(columns <= 0 || rows <= 0 || columns > 640 || rows > 400) {
    throw std::invalid_argument{"invalid mission map extent"};
  }
  int s = std::min(640 / columns, 400 / rows);
  framebuffer frame{columns * s, rows * s};
  frame.clear();
  std::vector<uint8_t> colours(heights.size());
  std::ranges::transform(heights, colours.begin(),
                         [](uint8_t h){return uint8_t(std::min(h, uint8_t(127)) / 8 + 16);});
  // The original's last-column test admits a linear wrap into the next row.
  // A last-row read can escape the allocation; use transparent zero there.
  auto sample{[&](size_t i){return i < colours.size() ? colours[i] : uint8_t(0);}};
  for(int y = y1, top{0}; y > y0; --y, top += s) {
    for(int x = x0, left{0}; x < x1; ++x, left += s) {
      uint8_t sw{0};
      uint8_t nw{0};
      uint8_t ne{0};
      uint8_t se{0};
      if(x >= 0 && y >= 0 && x < int(width) && y < int(width)) {
        size_t at = size_t(y) * width + x;
        sw = sample(at);
        nw = sample(at + width);
        ne = sample(at + width + 1);
        se = sample(at + 1);
      }
      draw_gouraud_triangle(frame, {{{left, top + s}, {left, top}, {left + s, top}}}, {sw, nw, ne},
                            frame.clip());
      draw_gouraud_triangle(frame, {{{left, top + s}, {left + s, top}, {left + s, top + s}}}, {sw, ne, se},
                            frame.clip());
    }
  }
  return {
      unsigned(frame.width()), unsigned(frame.height()), 0, {frame.pixels().begin(), frame.pixels().end()}};
}
auto build_navigation_map(terrain const &ground, rectangle bounds)->bitmap {
  if(ground.width() != ground.height()) {
    throw std::invalid_argument{"non-square mission map"};
  }
  std::vector<uint8_t> heights;
  heights.reserve(ground.surface_data().size());
  for(auto const &c : ground.surface_data()) {
    heights.push_back(c.height);
  }
  return build_navigation_map(ground.width(), ground.cell_shift(), heights, bounds);
}
auto place_navigation_map(rectangle bounds, vec2<int32_t> position, int32_t scale, int16_t heading,
                          vec2<int32_t> centre, std::optional<vec2<int32_t>> eye)->map_placement {
  if(scale <= 0) {
    throw std::invalid_argument{"non-positive navigation map scale"};
  }
  auto project{[&](int x, int y)->vec2<int32_t> {
    return {wrap_long(int64_t(x - position[0]) * 256) / scale + centre[0],
            wrap_long(int64_t(position[1] - y) * 256) / scale + centre[1]};
  }};
  auto a = project(bounds.left - 60000, bounds.bottom + 60000);
  auto b = project(bounds.right + 60000, bounds.top - 60000);
  int cos = model_cosine(heading);
  int sin = model_cosine(int(heading) - 16384);
  // F3 projects the hull at the cross, but rotates around the projected
  // camera (Win95 1.1 450328). A cockpit offset can survive the division.
  auto pivot = eye ? project((*eye)[0], (*eye)[1]) : centre;
  int x = pivot[0] - a[0];
  int y = pivot[1] - a[1];
  // Rotate pivot minus corner, then subtract. Rounding is significant here.
  vec2<int32_t> corner{pivot[0] - wrap_long((int64_t(x) * cos - int64_t(y) * sin + 8192) >> 14),
                       pivot[1] - wrap_long((int64_t(x) * sin + int64_t(y) * cos + 8192) >> 14)};
  return {corner, {b[0] - a[0], b[1] - a[1]}};
}
void draw_navigation_map(framebuffer &frame, bitmap const &map, rectangle bounds, vec2<int32_t> position,
                         int32_t scale, int16_t heading, vec2<int32_t> centre,
                         std::optional<vec2<int32_t>> eye) {
  auto p = place_navigation_map(bounds, position, scale, heading, centre, eye);
  draw_rotated_bitmap(frame, map, p.corner, heading, p.extent);
}
} // namespace earthsiege2

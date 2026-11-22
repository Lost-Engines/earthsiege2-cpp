#include "ui_primitives.h"
#include <algorithm>
#include "render/bitmap_raster.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
void draw_ellipse(framebuffer &f, vec2<int> c, int a, int b, uint8_t colour, bool filled) {
  if(a < 0 || b < 0) {
    throw std::invalid_argument{"negative ellipse radius"};
  }
  if(!a || !b) {
    f.fill({c[0] - a, c[1] - b, c[0] + a, c[1] + b}, colour);
    return;
  }
  std::vector<vec2<int>> rows(2 * b);
  int forward{0};
  int backward = int(rows.size()) - 1;
  int64_t a2 = int64_t(a) * a, b2 = int64_t(b) * b, x{0}, inner{0}, d = b2 - a2 * b + (a2 >> 2), dx{0},
          dy = 2 * a2 * b;
  int y = b;
  auto emit{[&]{
    if(forward <= backward) {
      rows[forward++] = {int(x), int(inner)};
      rows[backward--] = {int(x), int(inner)};
    }
  }};
  if(dy > 0) {
    do {
      if(d > 0) {
        emit();
        inner = x + 1;
        --y;
        dy -= 2 * a2;
        d -= dy;
      }
      ++x;
      dx += 2 * b2;
      d += b2 + dx;
    } while(dx < dy);
  }
  d += (((a2 - b2) * 3) / 2 - (dx + dy)) / 2;
  for(; y > 0; --y) {
    emit();
    if(d < 0) {
      ++x;
      inner = x;
      dx += 2 * b2;
      d += dx;
    }
    dy -= 2 * a2;
    d += a2 - dy;
  }
  for(size_t i{0}; i < rows.size(); ++i) {
    auto [outer, in] = rows[i];
    int sy = c[1] - b + int(i);
    if(filled) {
      f.fill({c[0] - outer, sy, c[0] + outer, sy}, colour);
    } else if(outer >= in) {
      f.fill({c[0] - outer, sy, c[0] - in, sy}, colour);
      f.fill({c[0] + in, sy, c[0] + outer, sy}, colour);
    }
  }
}
void draw_rotated_bitmap(framebuffer &f, bitmap const &image, vec2<int> corner, int16_t angle) {
  draw_rotated_bitmap(f, image, corner, angle, {int(image.width), int(image.height)});
}
void draw_rotated_bitmap(framebuffer &f, bitmap const &image, vec2<int> corner, int16_t angle,
                         vec2<int> extent) {
  int w = image.width;
  int h = image.height;
  int cos = model_cosine(angle);
  int sin = model_cosine(int(angle) - 16384);
  std::array<vec2<int32_t>, 4> points{{{0, 0}, {extent[0], 0}, extent, {0, extent[1]}}};
  for(auto &p : points) {
    auto x = p[0];
    auto y = p[1];
    p = {corner[0] + wrap_long((int64_t(x) * cos - int64_t(y) * sin + 8192) >> 14),
         corner[1] + wrap_long((int64_t(x) * sin + int64_t(y) * cos + 8192) >> 14)};
  }
  std::array<vec2<int32_t>, 4> uv{{{0, 0}, {w - 1, 0}, {w - 1, h - 1}, {0, h - 1}}};
  draw_bitmap_polygon(f, points, uv, image, f.clip());
}
} // namespace earthsiege2

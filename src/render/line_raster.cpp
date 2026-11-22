#include "line_raster.h"
#include <algorithm>
#include <cstdlib>
#include "simulation/fixed_math.h"

namespace earthsiege2 {

auto clip_line_rectangle(vec2<int32_t> &a, vec2<int32_t> &b, rectangle const bounds)->bool {
  auto const edge{[&](size_t axis, int limit, bool maximum){
    auto const outside{[&](auto const &p){return maximum ? p[axis] > limit : p[axis] < limit;}};
    if(!outside(a)) {
      if(!outside(b)) return true;
      std::swap(a, b);
    } else if(outside(b)) return false;
    auto const other{1 - axis};
    a[other] = wrap_long(a[other] + static_cast<int64_t>(a[other] - b[other]) * (limit - a[axis]) / (a[axis] - b[axis]));
    a[axis] = limit;
    return true;
  }};
  return edge(1, bounds.top, false) && edge(0, bounds.left, false) && edge(1, bounds.bottom, true) && edge(0, bounds.right, true);
}

void draw_line(framebuffer &target, vec2<int32_t> a, vec2<int32_t> b, rectangle bounds, uint8_t colour) {
  if(!clip_line_rectangle(a, b, bounds)) return;
  if(b[0] < a[0]) std::swap(a, b);
  auto const dx{b[0] - a[0]};
  auto const dy{std::abs(b[1] - a[1])};
  auto const direction{b[1] < a[1] ? -1 : 1};
  if(dx > dy) {
    int error{-dx};
    for(int i{0}; i <= dx; ++i) {
      target.pixel(a[0] + i, a[1], colour);
      error += 2 * dy;
      if(error >= 0) {
        error -= 2 * dx;
        a[1] += direction;
      }
    }
  } else {
    int error{-dy};
    for(int i{0}; i <= dy; ++i) {
      target.pixel(a[0], a[1] + i * direction, colour);
      error += 2 * dx;
      if(error >= 0) {
        error -= 2 * dy;
        ++a[0];
      }
    }
  }
}

} // namespace earthsiege2

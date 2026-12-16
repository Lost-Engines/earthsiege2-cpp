#include "heads_down_state.h"
#include <algorithm>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto cockpit_edge(int view, int map_origin_y, int x, int y)->int {
  if(x < 0 || x >= 640 || y < 0 || y >= 480) {
    return -1;
  }
  // Win95 0x433968 translates the inclusive rectangles on the scrolling
  // canvas. A whole-screen slide puts one column of the return strip offscreen.
  switch(view) {
  case 0:
    if(y >= 473) {
      return 0;
    }
    return x <= 10 ? 5 : x >= 629 ? 4 : -1;
  case 1:
    return y + map_origin_y >= 473 && y + map_origin_y <= 479 ? 1 : -1;
  case 2:
    return x <= 9 ? 6 : -1;
  case 3:
    return x >= 630 ? 6 : -1;
  default:
    return -1;
  }
}
auto queue_cockpit_view(int current, int pending, int command)->int {
  if(pending != -1) {
    return pending;
  }
  switch(command) {
  case 0:
    return current == 0 ? 0 : -1;
  case 1:
    return current == 1 ? 1 : -1;
  case 2:
    return current != 4 ? 2 : -1;
  case 3:
    return current == 4 ? 3 : -1;
  case 4:
    return current == 0 ? 4 : current == 3 ? 6 : -1;
  case 5:
    return current == 0 ? 5 : current == 2 ? 6 : -1;
  case 6:
    return current == 2 || current == 3 ? 6 : -1;
  default:
    return -1;
  }
}
void heads_down_map_state::configure(rectangle mission, vec2<int32_t> half_size) {
  bounds = mission;
  half = half_size;
  if(half[0] <= 0 || half[1] <= 0) {
    throw std::runtime_error{"empty heads-down map viewport"};
  }
  full = std::min((bounds.right - bounds.left) / 2 / half[0],
                  (bounds.bottom - bounds.top) / 2 / half[1]) *
         256;
  scale = full;
  recompute_step();
  // HddCommandScreen_Ctor takes one zoom-in step after fitting the mission box.
  zoom(true);
}
void heads_down_map_state::recompute_step() {
  // The original discards the high half of IMUL before its signed division.
  pan_step =
      full == 60000
          ? 5000
          : wrap_long(int64_t(wrap_long(int64_t((scale - 60000) >> 8) * 45000) / (full - 60000)) * 256 +
                      5000);
}
void heads_down_map_state::zoom(bool in) {
  auto step = std::max((full - 60000) / 25, 5000);
  auto next = scale + (in ? -step : step);
  if((in && next >= 60000) || (!in && next <= full)) {
    scale = next;
    recompute_step();
  }
}
void heads_down_map_state::move(int axis, int direction) {
  int edge = axis ? (direction > 0 ? bounds.bottom + 60000 : bounds.top - 60000)
                  : (direction > 0 ? bounds.right + 60000 : bounds.left - 60000);
  auto extent = wrap_long(int64_t(half.at(axis)) * scale) >> 8;
  int room = direction > 0 ? edge - centre[axis] - extent : centre[axis] - edge - extent;
  if(room > 0) {
    pan[axis] += direction * std::min(room, pan_step);
  }
}
void heads_down_map_state::clamp() {
  for(int axis{0}; axis < 2; ++axis) {
    auto extent = wrap_long(int64_t(half[axis]) * scale) >> 8;
    auto low = (axis ? bounds.top : bounds.left) - 60000 + extent;
    auto high = (axis ? bounds.bottom : bounds.right) + 60000 - extent;
    // Two ordered comparisons, including the degenerate crossed-bounds case.
    centre[axis] = std::min(std::max(centre[axis], low), high);
  }
}
void heads_down_map_state::follow(vec2<int32_t> player) {
  for(int i{0}; i < 2; ++i) {
    centre[i] = wrap_long(int64_t(player[i]) + pan[i]);
  }
  clamp();
}
auto heads_down_map_state::project(vec2<int32_t> point, vec2<int32_t> origin) const->vec2<int32_t> {
  return {wrap_long(int64_t(point[0] - centre[0]) * 256) / scale + half[0] + origin[0],
          half[1] + origin[1] - wrap_long(int64_t(point[1] - centre[1]) * 256) / scale};
}
auto heads_down_map_state::unproject(vec2<int32_t> point, vec2<int32_t> origin) const->vec2<int32_t> {
  return {centre[0] + int32_t(int64_t(point[0] - origin[0] - half[0]) * scale / 256),
          centre[1] - int32_t(int64_t(point[1] - origin[1] - half[1]) * scale / 256)};
}
auto paint_heads_down_marker(heads_down_marker const &m, std::span<bitmap const> icons)
->heads_down_marker_paint {
  heads_down_marker_paint out;
  int image = m.frame;
  auto p = m.point;
  p[0] -= m.extent / 2;
  p[1] -= m.extent / 2;
  if(m.kind == 0 || m.kind == 2) {
    int oct{0};
    if(m.heading > 0x1000 && m.heading < 0xf000) {
      oct = 7;
      for(unsigned edge{0x3000}; edge < m.heading; edge += 0x2000) {
        --oct;
      }
    }
    std::array constexpr frames{4, 0, 5, 1, 6, 2, 7, 3}, xs{0, 0, 0, 0, 0, -4, -8, -4},
        ys{-8, -4, 0, 0, 0, 0, 0, -4};
    p[0] += xs[oct];
    p[1] += ys[oct];
    if(!m.destroyed) {
      image += frames[oct];
    }
  }
  auto centre = p;
  centre[0] += m.extent / 2;
  centre[1] += m.extent / 2;
  bool ranged = m.kind == 1 || m.kind == 3;
  int apparent = (25000 << 7) / std::max(m.distance, 1);
  bool box = ranged && apparent < int(icons[image].height);
  out.half = box ? apparent / 2 : (m.nominal / 2) * 2;
  if(box) {
    for(int mode : {0, 4}) {
      out.commands.push_back(
          {1, mode, centre[0] - out.half, centre[1] - out.half, centre[0] + out.half, centre[1] + out.half});
    }
  } else {
    out.commands.push_back({0, image, p[0], p[1]});
  }
  if(m.kind == 1 && m.active && !m.destroyed) {
    int radius = (140000 << 8) / m.scale;
    centre[0] -= out.half / 2;
    centre[1] -= out.half / 2;
    out.commands.push_back(
        {2, 4, centre[0] - radius, centre[1] - radius, centre[0] + radius, centre[1] + radius});
  }
  return out;
}
} // namespace earthsiege2

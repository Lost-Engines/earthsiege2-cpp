#include "polygon_raster.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include "simulation/fixed_math.h"

namespace earthsiege2 {

std::vector<vec2<int32_t>> clip_polygon_rectangle(std::span<vec2<int32_t> const> const points,
                                                  rectangle const bounds) {
  /// Two slab passes preserve the original outside-endpoint rounding direction
  std::vector<vec2<int32_t>> clipped{points.begin(), points.end()};
  std::array<std::array<int32_t, 2>, 2> const limits{
      {{bounds.left, bounds.right}, {bounds.top, bounds.bottom}}};
  if(bounds.left > bounds.right || bounds.top > bounds.bottom) {
    return {};
  }
  for(unsigned int axis{0}; axis != 2 && !clipped.empty(); ++axis) {
    auto const low{limits[axis][0]};
    auto const high{limits[axis][1]};
    auto const side{[&](vec2<int32_t> const &p){return p[axis] < low ? -1 : p[axis] > high ? 1 : 0;}};
    std::vector<vec2<int32_t>> result;
    result.reserve(clipped.size() + 2);
    auto const crossing{[&](vec2<int32_t> const &from, vec2<int32_t> const &to, int const outside){
      vec2<int32_t> p{from};
      p[axis] = outside < 0 ? low : high;
      auto const along{wrap_long(static_cast<int64_t>(p[axis]) - from[axis])};
      auto const across{wrap_long(static_cast<int64_t>(to[1 - axis]) - from[1 - axis])};
      auto const distance{wrap_long(static_cast<int64_t>(to[axis]) - from[axis])};
      if(distance == 0) {
        throw std::domain_error{"viewport crossing has zero denominator"};
      }
      p[1 - axis] =
          wrap_long(static_cast<int64_t>(from[1 - axis]) + static_cast<int64_t>(along) * across / distance);
      return p;
    }};
    auto const *previous{&clipped.back()};
    for(auto const &current : clipped) {
      auto const a{side(*previous)};
      auto const b{side(current)};
      if(a == 0 && b == 0) {
        result.push_back(current);
      } else if(a != b) {
        if(a) {
          result.push_back(crossing(*previous, current, a));
        }
        if(b) {
          result.push_back(crossing(current, *previous, b));
        } else {
          result.push_back(current);
        }
      }
      previous = &current;
    }
    clipped = std::move(result);
  }
  return clipped;
}

polygon_edges make_polygon_edges(std::span<vec2<int32_t> const> const points) {
  /// Walk both authored chains using the native side-dependent Bresenham rules
  polygon_edges result;
  if(points.empty()) {
    return result;
  }
  size_t top{0};
  size_t bottom{0};
  for(size_t index{points.size() - 1}; index != 0; --index) {
    auto const &p{points[index]};
    if(p[1] < points[top][1] || (p[1] == points[top][1] && p[0] >= points[top][0])) {
      top = index;
    }
    if(p[1] > points[bottom][1] || (p[1] == points[bottom][1] && p[0] <= points[bottom][0])) {
      bottom = index;
    }
  }
  auto const first{points[top][1]};
  auto const last{points[bottom][1]};
  if(first < std::numeric_limits<int16_t>::min() || last > std::numeric_limits<int16_t>::max()) {
    throw std::out_of_range{"polygon rows exceed original edge table"};
  }
  result.first_row = static_cast<int16_t>(first);
  result.spans.resize(static_cast<size_t>(last - first + 1));
  if(first == last) {
    result.spans[0] = {
      .left{wrap_word(points[bottom][0])},
      .right{wrap_word(points[top][0])}
    };
    return result;
  }
  for(unsigned int side{0}; side != 2; ++side) {
    auto cursor{side ? top : bottom};
    auto const destination{side ? last : first};
    auto const put{[&](int32_t const x, int32_t const y){
      auto &span{result.spans.at(static_cast<size_t>(y - first))};
      if(side) {
        span.right = wrap_word(x);
      } else {
        span.left = wrap_word(x);
      }
    }};
    while(points[cursor][1] != destination) {
      vec2<int32_t> a{points[cursor]};
      cursor = (cursor + 1) % points.size();
      vec2<int32_t> b{points[cursor]};
      auto const dx{std::abs(b[0] - a[0])};
      auto const dy{std::abs(b[1] - a[1])};
      if(dy == 0) {
        put(side ? std::max(a[0], b[0]) : std::min(a[0], b[0]), a[1]);
      } else if(dx <= dy) {
        if(a[0] > b[0]) {
          std::swap(a, b);
        }
        auto x{a[0]};
        auto y{a[1]};
        int const step{b[1] >= a[1] ? 1 : -1};
        int error{2 * dx - dy};
        for(int row{0}; row <= dy; ++row) {
          put(x, y);
          if(error >= 0) {
            ++x;
            error -= 2 * dy;
          }
          error += 2 * dx;
          y += step;
        }
      } else {
        if((a[0] < b[0]) == static_cast<bool>(side)) {
          std::swap(a, b);
        }
        auto x{a[0]};
        auto y{a[1]};
        int const step_x{b[0] >= a[0] ? 1 : -1};
        int const step_y{b[1] >= a[1] ? 1 : -1};
        int error{2 * dy - dx};
        put(x, y);
        for(int column{0}; column != dx; ++column) {
          x += step_x;
          if(error >= 0) {
            y += step_y;
            error -= 2 * dx;
            put(x, y);
          }
          error += 2 * dy;
        }
      }
    }
  }
  return result;
}

void draw_solid_polygon(framebuffer &target, std::span<vec2<int32_t> const> const points,
                        rectangle const bounds, uint8_t const colour, polygon_winding const winding) {
  // Raster_FillPolygon tests the signed area before viewport clipping. Very
  // distant quads can reverse their winding after integer projection; clipping
  // and then choosing a side changes their thin edge pixels.
  std::vector<vec2<int32_t>> ordered{points.begin(), points.end()};
  if(ordered.empty()) {
    return;
  }
  int64_t area{0};
  auto const *previous{&ordered.back()};
  for(auto const &p : ordered) {
    area += static_cast<int64_t>(previous->at(0)) * p[1] - static_cast<int64_t>(p[0]) * previous->at(1);
    previous = &p;
  }
  if(winding == polygon_winding::detect && ordered.size() > 2 && area <= 0) {
    std::ranges::reverse(ordered);
  }
  auto clipped{clip_polygon_rectangle(ordered, bounds)};
  if(clipped.empty()) {
    return;
  }
  auto const edges{make_polygon_edges(clipped)};
  for(size_t row{0}; row != edges.spans.size(); ++row) {
    auto const &span{edges.spans[row]};
    auto const y{edges.first_row + static_cast<int>(row)};
    int left{span.left};
    int right{span.right};
    if(left <= right) {
      target.fill({left, y, right, y}, colour);
    }
  }
}

} // namespace earthsiege2

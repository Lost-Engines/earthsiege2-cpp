#include "bitmap_raster.h"
#include <algorithm>
#include <stdexcept>

namespace earthsiege2 {

void draw_bitmap_polygon(framebuffer &target, std::span<vec2<int32_t> const> points,
                         std::span<vec2<int32_t> const> coordinates, bitmap const &source,
                         rectangle bounds, bytes translation) {
  if(points.size() != coordinates.size()) throw std::invalid_argument{"bitmap polygon coordinate count"};
  if(points.size() < 3) return;
  if(!translation.empty() && translation.size() < 256) throw std::invalid_argument{"bitmap translation table is too short"};
  auto const top{static_cast<size_t>(std::ranges::min_element(points, {}, [](auto const &p){return p[1];}) - points.begin())};
  auto const bottom{static_cast<size_t>(std::ranges::max_element(points, {}, [](auto const &p){return p[1];}) - points.begin())};
  int const first{std::max({points[top][1], bounds.top, 0})};
  int const last{std::min({points[bottom][1], bounds.bottom + 1, target.height()})};
  if(last <= first) return;
  using edge = std::array<int64_t, 3>;
  std::array<std::vector<edge>, 2> edges;
  for(unsigned int side{0}; side < 2; ++side) {
    auto &rows{edges[side]};
    rows.resize(last - first);
    size_t index{top};
    while(index != bottom) {
      auto const next{(index + (side ? 1 : points.size() - 1)) % points.size()};
      auto const &a{points[index]};
      auto const &b{points[next]};
      int64_t const delta{static_cast<int64_t>(b[1]) - a[1]};
      if(delta < 0) throw std::invalid_argument{"bitmap polygon is not y-monotone"};
      if(delta) {
        int64_t const du{(static_cast<int64_t>(coordinates[next][0]) - coordinates[index][0]) * 65536 / delta};
        int64_t const dv{(static_cast<int64_t>(coordinates[next][1]) - coordinates[index][1]) * 65536 / delta};
        for(int y{std::max(first, a[1])}; y < std::min(last, b[1]); ++y) {
          int64_t const offset{static_cast<int64_t>(y) - a[1]};
          auto const dx{(static_cast<int64_t>(b[0]) - a[0]) * offset};
          auto const x{a[0] + (dx >= 0 ? (dx + delta - 1) / delta : dx / delta)};
          rows[y - first] = {x, coordinates[index][0] * 65536LL + du * offset, coordinates[index][1] * 65536LL + dv * offset};
        }
      }
      index = next;
    }
  }
  for(int y{first}; y < last; ++y) {
    auto const &a{edges[0][y - first]};
    auto const &b{edges[1][y - first]};
    if(a[0] > b[0]) break;
    auto const count{b[0] - a[0] + 1};
    auto const du{(b[1] - a[1]) / count};
    auto const dv{(b[2] - a[2]) / count};
    auto const left{std::max<int64_t>(a[0], std::max(bounds.left, 0))};
    auto const right{std::min<int64_t>(b[0], std::min(bounds.right, target.width() - 1))};
    auto u{a[1] + (du >> 1) + du * (left - a[0])};
    auto v{a[2] + (dv >> 1) + dv * (left - a[0])};
    for(auto x{left}; x <= right; ++x) {
      auto const sx{(u + 32768) >> 16};
      auto const sy{(v + 32768) >> 16};
      if(sx < 0 || sx >= source.width || sy < 0 || sy >= source.height) throw std::out_of_range{"bitmap polygon outside source"};
      auto const colour{source.pixels.at(sy * source.width + sx)};
      if(!translation.empty()) {
        target.pixel(x, y, translation[colour]);
      } else if(colour) target.pixel(x, y, colour);
      u += du;
      v += dv;
    }
  }
}

} // namespace earthsiege2

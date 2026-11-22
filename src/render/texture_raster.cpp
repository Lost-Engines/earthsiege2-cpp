#include "texture_raster.h"
#include <algorithm>
#include <cstdlib>
#include <limits>
#include <optional>
#include <stdexcept>
#include "simulation/fixed_math.h"

namespace earthsiege2 {
namespace {

auto multiply(int64_t a, int64_t b)->int32_t {
  return wrap_long((static_cast<int64_t>(wrap_long(a)) * wrap_long(b)) >> 16);
}

auto ratio(int64_t a, int32_t b)->int32_t {
  return b ? wrap_long(a * 65536 / b) : 0;
}

auto clip_axis(std::span<texture_vertex const> vertices, size_t axis, int low, int high)->std::vector<texture_vertex> {
  std::vector<texture_vertex> result;
  if(vertices.empty()) return result;
  auto const side{[&](auto const &p){return p[axis] < low ? -1 : p[axis] > high ? 1 : 0;}};
  auto const crossing{[&](texture_vertex const &from, texture_vertex const &to, int limit){
    if(from[axis] == limit || to[axis] == limit) return;
    auto const &a{from[axis] < to[axis] ? from : to};
    auto const &b{from[axis] < to[axis] ? to : from};
    int64_t const fraction{static_cast<int64_t>(limit - a[axis]) * 65536 / (b[axis] - a[axis])};
    texture_vertex point;
    for(size_t i{0}; i < 7; ++i) point[i] = wrap_long(a[i] + ((static_cast<int64_t>(b[i]) - a[i]) * fraction >> 16));
    point[axis] = limit;
    result.push_back(point);
  }};
  auto const *previous{&vertices.back()};
  for(auto const &current : vertices) {
    auto const a{side(*previous)};
    auto const b{side(current)};
    if(!a) {
      result.push_back(*previous);
    } else if(a != b) crossing(*previous, current, a < 0 ? low : high);
    if(b && a != b) crossing(*previous, current, b < 0 ? low : high);
    previous = &current;
  }
  return result;
}

struct edge_result {
  int top{0};
  size_t count{0};
};

auto build_edges(std::span<texture_vertex const> input, rectangle bounds, texture_workspace &workspace, int mode, bool perspective)->edge_result {
  std::vector<texture_vertex> points;
  for(auto const &p : input) {
    if(points.empty() || ((p[0] != points.back()[0] || p[1] != points.back()[1]) && (p[0] != points.front()[0] || p[1] != points.front()[1]))) points.push_back(p);
  }
  if(points.size() < 3) return {};
  int low{points[0][1]};
  int high{low};
  for(auto const &p : points) {
    low = std::min(low, p[1]);
    high = std::max(high, p[1]);
  }
  if(high - low > 65536) throw std::out_of_range{"texture edge table exceeds viewport range"};
  using pending_span = std::array<std::optional<texture_edge>, 2>;
  std::vector<pending_span> pending(static_cast<size_t>(high - low));
  size_t count{0};
  for(size_t side{0}; side < 2; ++side) {
    size_t index{0};
    for(size_t i{1}; i < points.size(); ++i) {
      auto const &p{points[i]};
      auto const &best{points[index]};
      if(p[1] < best[1] || (p[1] == best[1] && (side ? p[0] > best[0] : p[0] < best[0]))) index = i;
    }
    size_t visited{0};
    while(points[index][1] != high) {
      if(++visited > points.size()) throw std::runtime_error{"invalid texture edge chain"};
      auto const &a{points[index]};
      index = (index + (side ? 1 : points.size() - 1)) % points.size();
      auto const &b{points[index]};
      auto const dy{b[1] - a[1]};
      if(a[1] >= bounds.bottom) break;
      if(b[1] <= bounds.top || dy <= 0) continue;
      if(perspective && !side) count += dy;
      auto const reciprocal{65536 / dy};
      auto x{wrap_long(static_cast<int64_t>(a[0]) * 65536)};
      auto const dx{wrap_long(static_cast<int64_t>(b[0] - a[0]) * reciprocal)};
      int64_t u{static_cast<int64_t>(a[3]) * (perspective ? 1024 : 256)};
      int64_t v{static_cast<int64_t>(a[4]) * (perspective ? 1024 : 256)};
      auto q{wrap_long(static_cast<int64_t>(a[5]) * 1024)};
      auto const du{perspective ? multiply(b[3] - a[3], wrap_long(static_cast<int64_t>(reciprocal) * 1024)) : wrap_long(static_cast<int64_t>(b[3] - a[3]) * reciprocal * 256 >> 16)};
      auto const dv{perspective ? multiply(b[4] - a[4], wrap_long(static_cast<int64_t>(reciprocal) * 1024)) : wrap_long(static_cast<int64_t>(b[4] - a[4]) * reciprocal * 256 >> 16)};
      auto const dq{multiply(b[5] - a[5], wrap_long(static_cast<int64_t>(reciprocal) * 1024))};
      auto depth{wrap_long(static_cast<int64_t>(a[2]) * 256)};
      auto const dd{wrap_long(static_cast<int64_t>(b[2] - a[2]) * reciprocal) >> 8};
      auto light{a[6]};
      auto const dl{multiply(b[6] - a[6], reciprocal)};
      std::array<int32_t, 2> fit{};
      std::array<int32_t, 2> d1{};
      std::array<int32_t, 2> d2{};
      if(perspective) {
        for(size_t k{0}; k < 2; ++k) {
          fit[k] = ratio(a[k + 3], a[5]);
          auto const end{ratio(b[k + 3], b[5])};
          auto const middle{ratio(wrap_long(static_cast<int64_t>(a[k + 3]) + b[k + 3]) >> 1, wrap_long(static_cast<int64_t>(a[5]) + b[5]) >> 1)};
          auto const curve{wrap_long(2LL * wrap_long(static_cast<int64_t>(fit[k]) + end - 2LL * middle))};
          auto const second{multiply(multiply(curve, reciprocal), reciprocal)};
          d1[k] = wrap_long(static_cast<int64_t>(multiply(wrap_long(static_cast<int64_t>(end) - fit[k] - curve), reciprocal)) + second);
          d2[k] = wrap_long(2LL * second);
        }
      }
      for(int y{a[1]}; y < b[1]; ++y) {
        pending.at(static_cast<size_t>(y - low))[side] = texture_edge{x >> 16, perspective ? depth >> 4 : 0, wrap_long(u), wrap_long(v), perspective ? q : 0, light, fit[0], fit[1], wrap_long(u >> 32), wrap_long(v >> 32)};
        x = wrap_long(static_cast<int64_t>(x) + dx);
        u += du;
        v += dv;
        q = wrap_long(static_cast<int64_t>(q) + dq);
        depth = wrap_long(static_cast<int64_t>(depth) + dd);
        light = wrap_long(static_cast<int64_t>(light) + dl);
        for(size_t k{0}; k < 2; ++k) {
          fit[k] = wrap_long(static_cast<int64_t>(fit[k]) + d1[k]);
          d1[k] = wrap_long(static_cast<int64_t>(d1[k]) + d2[k]);
        }
      }
    }
  }
  if(!perspective) count = std::ranges::count_if(pending, [](auto const &row){return row[0].has_value();});
  if(pending.size() < count) pending.resize(count);
  // Both edge chains write the shared table, even beyond the span count
  // returned by the left chain. A later clipped polygon can read those rows.
  if(workspace.rows.size() < pending.size()) workspace.rows.resize(pending.size());
  for(size_t i{0}; i < pending.size(); ++i) {
    for(size_t side{0}; side < 2; ++side) {
      if(!pending[i][side]) continue;
      auto const &row{*pending[i][side]};
      auto &saved{workspace.rows[i][side]};
      if(perspective) {
        auto const old_light{saved[5]};
        saved = row;
        if(mode != 2) saved[5] = old_light;
      } else {
        for(size_t field : {0U, 2U, 3U}) saved[field] = row[field];
        if(mode == 2) saved[5] = row[5];
      }
    }
  }
  return {low, count};
}

void check_page(bytes page, bytes remap, bool translated = true) {
  if(page.size() != 65536 || (translated && remap.size() < 8192)) {
    throw std::invalid_argument{"texture requires a 256-square page and, for shaded draws, 32 palette translations"};
  }
}

void put(framebuffer &target, int x, int y, uint8_t value) {
  target.linear_pixel(x, y, value);
}

} // anonymous namespace

auto clip_texture(std::span<texture_vertex const> vertices, rectangle bounds)->std::vector<texture_vertex> {
  auto const horizontal{clip_axis(vertices, 0, bounds.left, bounds.right + 1)};
  return clip_axis(horizontal, 1, bounds.top, bounds.bottom + 1);
}

auto project_texture(std::span<vec3<int32_t> const> points, std::span<vec2<int32_t> const> uv,
                     std::span<uint8_t const> shades, texture_view const &view, int mode, bool perspective)->std::vector<texture_vertex> {
  if(points.size() != uv.size() || points.size() != shades.size() || view.shift > 30 || view.near_distance <= 0) throw std::invalid_argument{"invalid texture projection inputs"};
  if(points.empty()) return {};
  std::vector<texture_vertex> prepared;
  for(size_t i{0}; i < points.size(); ++i) {
    auto const &p{points[i]};
    bool const inside{p[1] >= view.near_distance};
    auto const scale{int64_t{1} << view.shift};
    auto const q{inside && perspective ? wrap_long(scale * 65536 / p[1]) : 0};
    prepared.push_back({inside ? wrap_long(wrap_long(p[0] * scale) / p[1] + view.centre[0]) : 0,
      inside ? wrap_long(static_cast<int64_t>(view.centre[1]) - wrap_long(p[2] * scale) / p[1]) : 0,
      perspective ? p[1] : 0, wrap_long(static_cast<int64_t>(uv[i][0]) * (perspective ? 65536 : 256)),
      wrap_long(static_cast<int64_t>(uv[i][1]) * (perspective ? 65536 : 256)), q, (shades[i] * 31) << 8});
  }
  std::vector<texture_vertex> result;
  size_t previous{points.size() - 1};
  for(size_t current{0}; current < points.size(); previous = current++) {
    auto const &pa{points[previous]};
    auto const &pb{points[current]};
    auto const &a{prepared[previous]};
    auto const &b{prepared[current]};
    bool const inside{pa[1] >= view.near_distance};
    if(inside) {
      auto p{a};
      if(perspective) {
        p[3] = multiply(p[3], p[5]);
        p[4] = multiply(p[4], p[5]);
      }
      if(mode != 2) p[6] = 0;
      result.push_back(p);
    }
    if(inside != (pb[1] >= view.near_distance)) {
      auto const t{ratio(static_cast<int64_t>(view.near_distance) - pa[1], pb[1] - pa[1])};
      texture_vertex p{wrap_long(static_cast<int64_t>(pa[0]) + multiply(pb[0] - pa[0], t) + view.centre[0]),
        wrap_long(static_cast<int64_t>(view.centre[1]) - pa[2] - multiply(pb[2] - pa[2], t)), view.near_distance, 0, 0, perspective ? 65536 : 0, 0};
      for(size_t field : {3U, 4U, 6U}) p[field] = wrap_long(static_cast<int64_t>(a[field]) + multiply(b[field] - a[field], t));
      if(mode != 2) p[6] = 0;
      result.push_back(p);
    }
  }
  return result;
}

void draw_linear_texture(framebuffer &target, std::span<texture_vertex const> vertices, bytes page, bytes remap,
                         rectangle bounds, texture_style style, texture_workspace &workspace) {
  check_page(page, remap, style.mode != 0);
  auto const clipped{clip_texture(vertices, bounds)};
  if(clipped.empty()) return;
  auto const spans{build_edges(clipped, bounds, workspace, style.mode, false)};
  for(size_t row{0}; row < spans.count; ++row) {
    auto const &a{workspace.rows[row][0]};
    auto const &b{workspace.rows[row][1]};
    int const count{b[0] - a[0] + 1};
    if(count <= 0) continue;
    auto const reciprocal{65536 / count};
    int64_t u{a[2]};
    int64_t v{a[3]};
    int64_t light{a[5]};
    int64_t const du{(static_cast<int64_t>(b[2]) - u) * reciprocal >> 16};
    int64_t const dv{(static_cast<int64_t>(b[3]) - v) * reciprocal >> 16};
    int64_t const dl{(static_cast<int64_t>(b[5]) - light) * reciprocal >> 16};
    for(int x{a[0]}; x <= b[0]; ++x) {
      uint8_t value{page[((v >> 16) & 255) * 256 + ((u >> 16) & 255)]};
      if(style.mode == 2 || !style.transparent || value) {
        if(style.mode) {
          auto const shade{style.mode == 2 ? light >> 16 : style.shade * 31 >> 8};
          auto const at{shade * 256 + value};
          if(at < 0 || at >= static_cast<int64_t>(remap.size())) throw std::out_of_range{"texture intensity outside translation table"};
          value = remap[static_cast<size_t>(at)];
        }
        put(target, x, spans.top + static_cast<int>(row), value);
      }
      u += du;
      v += dv;
      light += dl;
    }
  }
}

void draw_perspective_texture(framebuffer &target, std::span<texture_vertex const> vertices, bytes page, bytes remap,
                              rectangle bounds, texture_style style, texture_workspace &workspace) {
  check_page(page, remap);
  auto const clipped{clip_texture(vertices, bounds)};
  if(clipped.empty()) return;
  auto const spans{build_edges(clipped, bounds, workspace, style.mode, true)};
  unsigned int const shade{style.mode == 1 ? style.shade * 31U >> 8 : 128U * 31 >> 8};
  for(size_t row{0}; row < spans.count; ++row) {
    auto const &left{workspace.rows[row][0]};
    auto const &right{workspace.rows[row][1]};
    int const count{right[0] - left[0]};
    if(count <= 0) continue;
    auto const uvq{[](texture_edge const &r){
      return std::array<int64_t, 3>{static_cast<int64_t>(r[8]) * 4294967296LL + static_cast<uint32_t>(r[2]), static_cast<int64_t>(r[9]) * 4294967296LL + static_cast<uint32_t>(r[3]), r[4]};
    }};
    auto a{uvq(left)};
    auto const b{uvq(right)};
    auto const difference{std::abs(static_cast<int64_t>(left[4]) - right[4]) >> 12};
    int const k{left[4] == right[4] ? 10 : difference > 3000 ? 4 : difference > 1000 ? 5 : difference > 300 ? 6 : 7};
    int const block{1 << k};
    std::array<int64_t, 3> const step{(b[0] - a[0]) / count * block, (b[1] - a[1]) / count * block, (b[2] - a[2]) * block / count};
    vec2<int32_t> start{style.quadratic ? left[6] : ratio(a[0], wrap_long(a[2])), style.quadratic ? left[7] : ratio(a[1], wrap_long(a[2]))};
    int x{left[0]};
    int remaining{count};
    while(remaining > 0) {
      int const size{std::min(block, remaining)};
      vec2<int32_t> finish{};
      vec2<int32_t> delta{};
      if(remaining >= block) {
        for(size_t i{0}; i < 3; ++i) a[i] += step[i];
        for(size_t i{0}; i < 2; ++i) {
          finish[i] = ratio(a[i], wrap_long(a[2]));
          delta[i] = wrap_long(static_cast<int64_t>(finish[i]) - start[i]) >> k;
        }
      } else {
        for(size_t i{0}; i < 2; ++i) {
          finish[i] = style.quadratic ? right[i + 6] : ratio(b[i], wrap_long(b[2]));
          delta[i] = multiply(wrap_long(static_cast<int64_t>(finish[i]) - start[i]), 65536 / remaining);
        }
      }
      auto uv{start};
      for(int i{0}; i < size; ++i) {
        uint8_t const value{page[((uv[1] >> 16) & 255) * 256 + ((uv[0] >> 16) & 255)]};
        if(!style.transparent || value) put(target, x + i, spans.top + static_cast<int>(row), remap[shade * 256 + value]);
        for(size_t j{0}; j < 2; ++j) uv[j] = wrap_long(static_cast<int64_t>(uv[j]) + delta[j]);
      }
      x += size;
      remaining -= size;
      start = finish;
    }
  }
}

} // namespace earthsiege2

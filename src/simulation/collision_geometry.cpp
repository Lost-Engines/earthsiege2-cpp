#include "collision_geometry.h"
#include <algorithm>
#include "simulation/fixed_math.h"
#include "simulation/footsteps.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto cluster_bound(std::span<std::array<int16_t, 4> const> spheres)->std::array<int16_t, 4> {
  vec3<int16_t> low{10000, 10000, 10000};
  vec3<int16_t> high{-10000, -10000, -10000};
  for(auto const &s : spheres) {
    for(size_t i{0}; i < 3; ++i) {
      low[i] = std::min(low[i], wrap_word(int(s[i]) - s[3]));
      high[i] = std::max(high[i], wrap_word(int(s[i]) + s[3]));
    }
  }
  std::array<int16_t, 4> result;
  vec3<int32_t> extent;
  for(size_t i{0}; i < 3; ++i) {
    result[i] = wrap_word(int(low[i]) + high[i]) >> 1;
    extent[i] = wrap_word(int(high[i]) - result[i]);
  }
  result[3] = wrap_word(fast_distance(extent));
  return result;
}
collision_geometry::collision_geometry(std::vector<collision_node> source) {
  for(auto &n : source) {
    node bound{n.part, {}};
    for(auto &c : n.clusters) {
      auto b = cluster_bound(c.spheres);
      bound.clusters.push_back({std::move(c), b});
    }
    data.push_back(std::move(bound));
  }
}
auto collision_geometry::hit(model_part const &shape, std::span<model_transform const> nodes,
                             model_transform const &frame, int32_t limit, int16_t slack,
                             std::span<int16_t const> health) const->std::optional<component_hit> {
  std::optional<component_hit> best;
  for(auto const &n : data) {
    auto pose = frame;
    if(n.part >= 0) {
      auto index = model_part_node(shape, n.part);
      if(index >= 0) {
        pose = compose_transforms(nodes.at(size_t(index)), frame);
      }
    }
    for(auto const &c : n.clusters) {
      if(!health.at(size_t(c.source.component))) {
        continue;
      }
      auto const &b{c.bound};
      auto v = transform_point({b[0], b[1], b[2]}, pose);
      if(uint32_t(limit) + uint32_t(b[3]) <= uint32_t(v[1]) ||
         fast_distance_2d(v[0], v[2]) >= int(b[3]) + slack) {
        continue;
      }
      bool any{false};
      for(auto const &s : c.source.spheres) {
        auto p = transform_point({s[0], s[1], s[2]}, pose);
        if(uint32_t(p[1]) >= uint32_t(limit)) {
          continue;
        }
        auto distance = fast_distance_2d(p[0], p[2]);
        auto radius = wrap_word(int(slack) + s[3]);
        if(distance >= 32767 || uint16_t(distance + radius) >= uint16_t(int(radius) * 2)) {
          continue;
        }
        limit = std::max(0, wrap_long(int64_t(p[1]) - radius + distance));
        any = true;
      }
      if(any) {
        best = component_hit{wrap_long(int64_t(limit) + 1), c.source.component};
      }
    }
  }
  return best;
}
namespace {
auto height_around(collision_heightfield const &g, vec3<int32_t> const &p, int16_t radius)->int32_t {
  if((1 << (g.cell_shift - 1)) >= radius) {
    auto x = wrap_word(p[0] >> g.cell_shift);
    auto y = wrap_word(p[1] >> g.cell_shift);
    return x >= 0 && x < g.size[0] && y >= 0 && y < g.size[1]
               ? g.heights[g.cells.at(size_t(y) * g.size[0] + x)]
               : 0;
  }
  int x0 = std::max(0, int(wrap_word(wrap_long(int64_t(p[0]) - radius) >> g.cell_shift)));
  int y0 = std::max(0, int(wrap_word(wrap_long(int64_t(p[1]) - radius) >> g.cell_shift)));
  int x1 = std::min(int(g.size[0]) - 1, int(wrap_word(wrap_long(int64_t(p[0]) + radius) >> g.cell_shift)));
  int y1 = std::min(int(g.size[1]) - 1, int(wrap_word(wrap_long(int64_t(p[1]) + radius) >> g.cell_shift)));
  int32_t best{0};
  for(int y = y0; y <= y1; ++y) {
    for(int x = x0; x <= x1; ++x) {
      best = std::max(best, g.heights[g.cells.at(size_t(y) * g.size[0] + x)]);
    }
  }
  return best;
}
auto origin(collision_heightfield const &g)->vec3<int32_t> {
  return {wrap_word(int64_t(g.origin[0]) * (1 << g.cell_shift)),
          wrap_word(int64_t(g.origin[1]) * (1 << g.cell_shift)), 0};
}
} // anonymous namespace
auto grid_height(collision_heightfield const &g, vec3<int32_t> const &point, int16_t radius)->int32_t {
  if(!g.size[0]) {
    return 0;
  }
  auto p = point;
  auto offset = origin(g);
  for(size_t i{0}; i < 2; ++i) {
    p[i] = wrap_long(int64_t(p[i]) + offset[i]);
  }
  return height_around(g, p, radius);
}
auto grid_ray(collision_heightfield const &g, vec3<int32_t> const &a, vec3<int32_t> const &b, int16_t radius)
->std::optional<vec3<int32_t>> {
  if(!g.size[0] || (a[2] >= g.heights[255] && b[2] >= g.heights[255])) {
    return {};
  }
  auto offset = origin(g);
  vec3<int32_t> p;
  vec3<int32_t> vector;
  for(size_t i{0}; i < 3; ++i) {
    p[i] = wrap_long(int64_t(a[i]) + offset[i]);
    vector[i] = wrap_long(int64_t(b[i]) - a[i]);
  }
  auto step = wrap_word((1 << g.cell_shift) + int(radius));
  if(!step) {
    return {};
  }
  auto magnitude = fast_distance(vector);
  vec3<int32_t> delta{};
  if(magnitude) {
    auto factor = wrap_word(int64_t(step) * 65536 / magnitude);
    for(size_t i{0}; i < 3; ++i) {
      delta[i] = fixed_multiply(vector[i], factor, 16);
    }
  }
  int count = wrap_word(int64_t(magnitude) / step + 1);
  for(int i{0}; i < count; ++i) {
    auto height = height_around(g, p, radius);
    if(height && height > p[2]) {
      for(size_t j{0}; j < 3; ++j) {
        p[j] = wrap_long(int64_t(p[j]) - offset[j]);
      }
      return p;
    }
    for(size_t j{0}; j < 3; ++j) {
      p[j] = wrap_long(int64_t(p[j]) + delta[j]);
    }
  }
  return {};
}
auto grid_ray_distance(collision_heightfield const &grid, model_transform const &object,
                       int32_t object_radius, model_transform const &ray, int32_t length, int16_t slack)
->std::optional<int32_t> {
  auto difference{[](auto const &a, auto const &b){
    vec3<int32_t> result;
    for(size_t i{0}; i < 3; ++i) {
      result[i] = wrap_long(int64_t(a[i]) - b[i]);
    }
    return result;
  }};
  int reach = object_radius + slack;
  if(grid.cells.empty() || fast_distance(difference(object.translation, ray.translation)) > reach + length) {
    return {};
  }
  auto centre = transform_point(object.translation, inverse_transform(ray));
  if(centre[0] >= reach || centre[0] <= -reach || centre[1] <= -reach || centre[1] >= length + reach) {
    return {};
  }
  auto inverse = inverse_transform(object);
  auto start = transform_point(ray.translation, inverse);
  auto end = transform_point(transform_point({0, length, 0}, ray), inverse);
  if(auto hit = grid_ray(grid, start, end, slack)) {
    return fast_distance(difference(*hit, start));
  }
  return {};
}
} // namespace earthsiege2

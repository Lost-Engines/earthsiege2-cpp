// Frustum arithmetic and half-plane selectors follow the attributed Herculan
// analysis. The ordered walk is compared with the original terrain callbacks.
#include "terrain_region.h"
#include <algorithm>
#include <limits>
#include <optional>
#include <stdexcept>
#include "render/polygon_raster.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"

namespace earthsiege2 {
namespace {

struct plane {
  vec3<int32_t> normal{};
  int32_t distance{0};
};

auto dot(vec3<int32_t> const &a, vec3<int32_t> const &b)->int32_t {
  int64_t sum{0};
  for(size_t i{0}; i < 3; ++i) sum += static_cast<int64_t>(a[i]) * b[i];
  return wrap_long(sum);
}

auto subtract(vec3<int32_t> const &a, vec3<int32_t> const &b)->vec3<int32_t> {
  vec3<int32_t> result;
  for(size_t i{0}; i < 3; ++i) result[i] = wrap_long(static_cast<int64_t>(a[i]) - b[i]);
  return result;
}

auto negate(vec3<int32_t> const &a)->vec3<int32_t> {
  return subtract({}, a);
}

auto integer_root(uint32_t value)->uint32_t {
  uint32_t result{0};
  uint32_t bit{1u << 30};
  while(bit > value) bit >>= 2;
  while(bit) {
    if(value >= result + bit) {
      value -= result + bit;
      result = (result >> 1) + bit;
    } else {
      result >>= 1;
    }
    bit >>= 2;
  }
  return result;
}

auto through(vec3<int32_t> const &point, vec3<int32_t> normal)->plane {
  bool const exact{std::ranges::all_of(normal, [](auto v){return v > -15001 && v < 15001;})};
  auto const length{exact ? static_cast<int32_t>(integer_root(static_cast<uint32_t>(dot(normal, normal)))) : fast_distance(normal)};
  if(!length) throw std::invalid_argument{"zero frustum plane normal"};
  for(auto &v : normal) v = wrap_long(static_cast<int64_t>(v) * 2048 / length);
  return {normal, wrap_long(-static_cast<int64_t>(dot(point, normal)))};
}

auto classify(plane const &p, vec3<int32_t> const &point)->int {
  auto const value{dot(p.normal, point)};
  auto const boundary{wrap_long(-static_cast<int64_t>(p.distance))};
  return value > boundary ? 1 : value < boundary ? -1 : 0;
}

auto crossing(plane const &p, vec3<int32_t> const &from, vec3<int32_t> const &to)->std::optional<vec3<int32_t>> {
  auto const run{subtract(to, from)};
  auto const denominator{dot(p.normal, run)};
  if(!denominator) return {};
  auto const numerator{wrap_long(-static_cast<int64_t>(dot(p.normal, from)) - p.distance)};
  if(denominator < 0 ? numerator > 0 || numerator < denominator : numerator < 0 || numerator > denominator) return {};
  vec3<int32_t> result;
  for(size_t i{0}; i < 3; ++i) result[i] = wrap_long(static_cast<int64_t>(run[i]) * numerator / denominator + from[i]);
  return result;
}

auto keep_front(plane const &p, std::span<vec3<int32_t> const> polygon)->std::vector<vec3<int32_t>> {
  std::vector<vec3<int32_t>> front;
  if(polygon.size() < 3) return front;
  size_t back{0};
  bool front_on_plane{true};
  bool back_on_plane{true};
  auto previous{polygon.back()};
  int previous_side{classify(p, previous)};
  for(auto const &current : polygon) {
    int const side{classify(p, current)};
    switch(previous_side * 3 + side) {
    case 1:
    case 4:
      front.push_back(current);
      front_on_plane = false;
      break;
    case 2:
      if(auto const hit{crossing(p, previous, current)}) {
        front.push_back(*hit);
        back += 2;
        back_on_plane = false;
      }
      break;
    case -4:
    case -1:
      ++back;
      back_on_plane = false;
      break;
    case -3:
    case 0:
    case 3:
      ++back;
      front.push_back(current);
      break;
    case -2:
      if(auto const hit{crossing(p, previous, current)}) {
        ++back;
        front.push_back(*hit);
        front.push_back(current);
        front_on_plane = false;
      }
      break;
    }
    previous = current;
    previous_side = side;
  }
  if(front.size() < 3) {
    front.clear();
    front_on_plane = true;
  }
  if(back < 3) back_on_plane = true;
  return front_on_plane && back_on_plane ? std::vector<vec3<int32_t>>{polygon.begin(), polygon.end()} : front;
}

auto half(std::span<vec2<int32_t> const> polygon, bool high, size_t axis, int32_t value)->std::vector<vec2<int32_t>> {
  std::vector<vec2<int32_t>> result;
  if(polygon.empty()) return result;
  static std::array<uint8_t, 19> constexpr selector{1, 2, 3, 1, 2, 2, 4, 2, 2, 0, 2, 2, 4, 2, 2, 1, 3, 2, 1};
  auto const side{[&](auto const &p){return p[axis] > value ? 1 : p[axis] < value ? -1 : 0;}};
  auto previous{polygon.back()};
  int previous_side{side(previous)};
  for(auto const &p : polygon) {
    auto const current_side{side(p)};
    auto const action{selector[(high ? 0 : 10) + previous_side * 3 + current_side + 4]};
    if(action == 3 || action == 4) {
      auto hit{previous};
      hit[axis] = value;
      auto const product{wrap_long(static_cast<int64_t>(value - previous[axis]) * (p[1 - axis] - previous[1 - axis]))};
      hit[1 - axis] += product / (p[axis] - previous[axis]);
      result.push_back(hit);
    }
    if(action == 2 || action == 3) result.push_back(p);
    previous = p;
    previous_side = current_side;
  }
  return result;
}

auto spans(std::vector<vec2<int32_t>> polygon)->polygon_edges {
  if(polygon.size() > 2) {
    int64_t area{0};
    for(size_t i{0}; i < polygon.size(); ++i) {
      auto const &p{polygon[i]};
      auto const &q{polygon[(i + 1) % polygon.size()]};
      area += static_cast<int64_t>(p[0]) * q[1] - static_cast<int64_t>(q[0]) * p[1];
    }
    if(area <= 0) std::ranges::reverse(polygon);
  }
  return make_polygon_edges(polygon);
}

} // anonymous namespace

void terrain_region::update(unsigned int columns, unsigned int rows, unsigned int cell_shift, int32_t highest,
                            vec3<int32_t> const &position, vec3<int16_t> const &angles,
                            camera_projection const &projection, rectangle bounds, unsigned int detail) {
  if(columns < 2 || rows < 2 || cell_shift < 1 || cell_shift > 20 || detail > 2 || projection.perspective_shift > 20) throw std::invalid_argument{"invalid terrain view"};
  radius = std::array<int32_t, 3>{6, 10, 14}[detail];
  if(cell_shift > 14) radius >>= cell_shift - 14;
  int const far{radius << cell_shift};
  int const margin{(1 << cell_shift) + (1 << (cell_shift - 1))};
  auto const rotation{rotation_transform(angles)};
  auto camera{rotation};
  camera.translation = position;
  camera = inverse_transform(camera);
  origin = camera.translation;
  step_x = rotate_vector({1 << cell_shift, 0, 0}, camera);
  step_y = rotate_vector({0, 1 << cell_shift, 0}, camera);
  int const x0{std::max(0, position[0] - far)};
  int const y0{std::max(0, position[1] - far)};
  int const x1{std::min(position[0] + far, static_cast<int>(columns - 2) << cell_shift)};
  int const y1{std::min(position[1] + far, static_cast<int>(rows - 2) << cell_shift)};
  visible = false;
  if(x1 < x0 || y1 < y0 || !far) return;
  std::vector<vec3<int32_t>> points{{x0, y0, 0}, {x0, y1, 0}, {x1, y1, 0}, {x1, y0, 0}};
  auto const rotate{[&](vec3<int32_t> v){return rotate_vector(v, rotation);}};
  auto const scaled{[&](int value){return wrap_long(static_cast<int64_t>(value) * far) >> projection.perspective_shift;}};
  auto const ahead{rotate({0, far, 0})};
  auto const above{rotate({0, 0, margin})};
  auto const beside{rotate({margin, 0, 0})};
  // ViewFrustum_Build subtracts inclusive clip edges without adding one.
  int const width{bounds.right - bounds.left};
  int const height{bounds.bottom - bounds.top};
  int const cx{projection.centre[0] - bounds.left};
  int const cy{projection.centre[1] - bounds.top};
  std::array<plane, 6> planes{
    through(rotate({0, -margin, 0}), ahead), through(ahead, negate(ahead)),
    through(above, rotate({0, scaled(cy), -far})), through(negate(above), rotate({0, scaled(height - cy), far})),
    through(negate(beside), rotate({far, scaled(cx), 0})), through(beside, rotate({-far, scaled(width - cx), 0}))};
  for(auto &p : points) p = subtract(p, position);
  for(size_t index : {4, 5, 2, 3, 1, 0}) {
    auto p{planes[index]};
    bool const vertical{p.normal[2] == 0 && (p.normal[0] || p.normal[1])};
    if(!vertical && p.normal[2] > 0) p.distance = wrap_long(static_cast<int64_t>(p.distance) + static_cast<int64_t>(highest) * p.normal[2]);
    points = keep_front(p, points);
  }
  visible = !points.empty();
  if(!visible) return;
  polygon.clear();
  for(auto const &p : points) polygon.push_back({wrap_long(static_cast<int64_t>(p[0]) + position[0]) >> cell_shift, wrap_long(static_cast<int64_t>(p[1]) + position[1]) >> cell_shift});
}

auto terrain_cell_order(std::span<vec2<int32_t> const> polygon, vec2<int32_t> const &centre, bool by_column)->std::vector<vec2<int32_t>> {
  std::vector<vec2<int32_t>> points{polygon.begin(), polygon.end()};
  std::vector<vec2<int32_t>> result;
  auto const [cx, cy]{centre};
  if(by_column) {
    for(auto &p : points) p = {cx + p[1] - cy, cy - p[0] + cx};
  }
  auto const emit{[&](int x, int y){
    result.push_back(by_column ? vec2<int32_t>{cx + cy - y, cy + x - cx} : vec2<int32_t>{x, y});
  }};
  for(unsigned int side{0}; side < 2; ++side) {
    auto const h{half(points, side == 0, 1, cy + (side == 0))};
    auto const a{spans(half(h, side == 0, 0, cx + (side == 0 ? 1 : -1)))};
    auto const b{spans(half(h, side != 0, 0, cx))};
    int const first{std::min(a.spans.empty() ? std::numeric_limits<int>::max() : a.first_row, b.spans.empty() ? std::numeric_limits<int>::max() : b.first_row)};
    int const last{std::max(a.spans.empty() ? -1 : a.first_row + static_cast<int>(a.spans.size()) - 1, b.spans.empty() ? -1 : b.first_row + static_cast<int>(b.spans.size()) - 1)};
    if(last < 0 || first > last) continue;
    auto const run{[&](polygon_edges const &edges, int row, bool reverse){
      int const index{row - edges.first_row};
      if(index < 0 || static_cast<size_t>(index) >= edges.spans.size()) return;
      auto const &span{edges.spans[index]};
      if(reverse) {
        for(int x{span.right}; x >= span.left; --x) emit(x, row);
      } else {
        for(int x{span.left}; x <= span.right; ++x) emit(x, row);
      }
    }};
    int const step{side ? 1 : -1};
    int const begin{side ? first : last};
    int const end{side ? last : first};
    for(int row{begin}; row != end + step; row += step) {
      run(a, row, side == 0);
      run(b, row, side != 0);
    }
  }
  return result;
}

} // namespace earthsiege2

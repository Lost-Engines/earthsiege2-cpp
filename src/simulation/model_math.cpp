#include "model_math.h"
#include <cstdlib>
#include "fixed_math.h"
#include "original_tables.h"

namespace earthsiege2 {
namespace {

std::array<std::array<size_t, 3>, 3> constexpr indices{{{0, 2, 6}, {1, 3, 7}, {4, 5, 8}}};

auto rounded(int64_t value)->int32_t {
  return wrap_long((value + 8192) >> 14);
}

} // anonymous namespace

auto inverse_plane_distance(vec3<int32_t> const &eye, model_transform const &transform, vec3<int16_t> const &normal)->int32_t {
  vec3<int32_t> relative;
  for(size_t i{0}; i < 3; ++i) relative[i] = wrap_long(static_cast<int64_t>(eye[i]) - transform.translation[i]);
  auto matrix{transform};
  matrix.type = 2;
  matrix.translation = {};
  auto const local{rotate_vector(relative, inverse_transform(matrix))};
  int64_t result{0};
  for(size_t i{0}; i < 3; ++i) result += static_cast<int64_t>(local[i]) * normal[i];
  return wrap_long(result);
}

auto interpolate_pose(animation_pose const &from, animation_pose const &to, int16_t fraction)->animation_pose {
  animation_pose result;
  for(size_t i{0}; i < 3; ++i) {
    result.rotation[i] = static_cast<uint16_t>(wrap_word(from.rotation[i] + (wrap_word(static_cast<int>(to.rotation[i]) - from.rotation[i]) * fraction >> 10)));
    result.translation[i] = wrap_word(from.translation[i] + (wrap_word(static_cast<int>(to.translation[i]) - from.translation[i]) * fraction >> 10));
  }
  return result;
}

auto model_cosine(int32_t angle)->int16_t {
  auto const value{wrap_word(angle)};
  auto const index{std::abs((value >> 4) + ((value >> 3) & 1))};
  return index < 1024 ? cosine_table[index] : -cosine_table[2048 - index];
}

auto direction_angle(int32_t x, int32_t y)->int16_t {
  auto const a{std::abs(static_cast<int64_t>(x))};
  auto const b{std::abs(static_cast<int64_t>(y))};
  auto angle{[](int64_t small, int64_t large){
    auto const q{((small << 9) + (large >> 1)) / large};
    return q ? (q << 2) + arctangent_table[q] : 0;
  }};
  int64_t value{b == 0 ? 0 : b <= a ? angle(b, a) : 4096 - angle(a, b)};
  if(x < 0) value = 8192 - value;
  if(y < 0) value = 16384 - value;
  return wrap_word(value * 4);
}

auto rotation_transform(vec3<int16_t> const &angles)->model_transform {
  /// Sum/difference identities retain the original intermediate rounding points.
  int const a{angles[0]};
  int const b{angles[1]};
  int const c{angles[2]};
  auto const cosine{model_cosine};
  model_transform t;
  if(!a && !b) {
    if(c) {
      t.basis = {cosine(c), cosine(c - 16384), wrap_word(-cosine(c - 16384)), cosine(c), 0, 0, 0, 0, 16384};
      t.type = 1;
    }
    return t;
  }
  int const s{cosine(a - 16384)};
  int const pc{(cosine(b - c) + cosine(b + c)) >> 1};
  int const mc{(cosine(b - c) - cosine(b + c)) >> 1};
  int const ps{(cosine(b + c - 16384) + cosine(c - b - 16384)) >> 1};
  int const ms{(cosine(b + c - 16384) - cosine(c - b - 16384)) >> 1};
  t.basis = {
    wrap_word(pc - rounded(s * mc)), wrap_word(ps + rounded(s * ms)),
    wrap_word(-((cosine(c - a - 16384) + cosine(c + a - 16384)) >> 1)), wrap_word((cosine(a - c) + cosine(c + a)) >> 1),
    wrap_word(-(cosine(b - a - 16384) + cosine(b + a - 16384)) >> 1), wrap_word(s),
    wrap_word(ms + rounded(s * ps)), wrap_word(mc - rounded(s * pc)), wrap_word((cosine(a - b) + cosine(b + a)) >> 1),
  };
  t.type = a ? 3 : 2;
  return t;
}

auto rotate_vector(vec3<int32_t> const &point, model_transform const &transform)->vec3<int32_t> {
  if(!transform.type) return point;
  vec3<int32_t> result{};
  for(size_t row{0}; row < 3; ++row) {
    if(transform.type == 1 && row == 2) {
      result[row] = point[row];
    } else {
      int64_t sum{0};
      for(size_t column{0}; column < 3; ++column) sum += static_cast<int64_t>(point[column]) * transform.basis[indices[row][column]];
      result[row] = rounded(sum);
    }
  }
  return result;
}

auto transform_point(vec3<int32_t> const &point, model_transform const &transform)->vec3<int32_t> {
  auto result{rotate_vector(point, transform)};
  for(size_t i{0}; i < 3; ++i) result[i] = wrap_long(static_cast<int64_t>(result[i]) + transform.translation[i]);
  return result;
}

auto compose_transforms(model_transform const &local, model_transform const &parent)->model_transform {
  model_transform result;
  if(!local.type) {
    result.basis = parent.basis;
    result.type = parent.type;
  } else if(!parent.type) {
    result.basis = local.basis;
    result.type = local.type;
  } else {
    for(size_t row{0}; row < 3; ++row) {
      for(size_t column{0}; column < 3; ++column) {
        int64_t sum{0};
        for(size_t k{0}; k < 3; ++k) sum += static_cast<int64_t>(parent.basis[indices[row][k]]) * local.basis[indices[k][column]];
        result.basis[indices[row][column]] = wrap_word(rounded(sum));
      }
    }
    result.type = local.type == 1 && parent.type == 1 ? 1 : 2;
  }
  result.translation = transform_point(local.translation, parent);
  return result;
}

auto inverse_transform(model_transform const &transform)->model_transform {
  auto result{transform};
  for(size_t row{0}; row < 3; ++row) {
    for(size_t column{0}; column < 3; ++column) result.basis[indices[row][column]] = transform.basis[indices[column][row]];
  }
  vec3<int32_t> negative{};
  for(size_t i{0}; i < 3; ++i) negative[i] = wrap_long(-static_cast<int64_t>(transform.translation[i]));
  result.translation = rotate_vector(negative, result);
  return result;
}

auto transform_angles(model_transform const &transform)->vec3<int16_t> {
  auto const &m{transform.basis};
  int const a{(std::abs(static_cast<int>(m[5])) + 2) >> 2};
  int const pitch{(a <= 3583 ? arcsine_low[(a + 4) >> 3] : arcsine_high.at(a - 3584)) * (m[5] < 0 ? -1 : 1)};
  if(std::abs(pitch) == 16384) return {wrap_word(pitch), 0, direction_angle(m[0], m[1])};
  return {wrap_word(pitch), direction_angle(m[8], -m[4]), direction_angle(m[3], -m[2])};
}

} // namespace earthsiege2

#include "fixed_math.h"
#include <algorithm>
#include <bit>
#include <cstdlib>

namespace earthsiege2 {

auto wrap_word(int64_t value)->int16_t {
  return std::bit_cast<int16_t>(static_cast<uint16_t>(value));
}

auto wrap_long(int64_t value)->int32_t {
  return std::bit_cast<int32_t>(static_cast<uint32_t>(value));
}

auto fixed_multiply(int32_t a, int32_t b, unsigned int shift)->int32_t {
  return wrap_long((static_cast<int64_t>(a) * b) >> shift);
}

auto integrate(int32_t rate, int32_t delta)->int16_t {
  return static_cast<int16_t>(std::clamp((wrap_word(rate) * wrap_word(delta)) >> 8, -32767, 32767));
}

auto countdown(int32_t value, int32_t delta)->int16_t {
  return std::max<int16_t>(0, wrap_word(static_cast<int64_t>(value) - wrap_word(delta)));
}

auto countdown_long(int32_t value, int32_t delta)->int32_t {
  return std::max(0, wrap_long(static_cast<int64_t>(value) - wrap_word(delta)));
}

auto approach(int32_t current, int32_t target, int32_t step)->std::pair<int16_t, int16_t> {
  current = wrap_word(current);
  target = wrap_word(target);
  step = wrap_word(step);
  if(target < current) {
    current = wrap_word(current - step);
    return current <= target ? std::pair{wrap_word(target), int16_t{}} : std::pair{wrap_word(current), wrap_word(current - target)};
  }
  if(target > current) {
    current = wrap_word(current + step);
    return current >= target ? std::pair{wrap_word(target), int16_t{}} : std::pair{wrap_word(current), wrap_word(target - current)};
  }
  return {wrap_word(current), 0};
}

auto fast_distance_2d(int32_t x, int32_t y)->int32_t {
  auto const a{std::abs(static_cast<int64_t>(x))};
  auto const b{std::abs(static_cast<int64_t>(y))};
  return wrap_long(std::max(a, b) + (std::min(a, b) >> 1));
}

auto fast_distance(vec3<int32_t> const &delta)->int32_t {
  std::array<int64_t, 3> a{std::abs(static_cast<int64_t>(delta[0])), std::abs(static_cast<int64_t>(delta[1])), std::abs(static_cast<int64_t>(delta[2]))};
  std::ranges::sort(a, std::greater<>{});
  return wrap_long(a[0] + (a[1] >> 2) + (a[1] >> 4) + (a[1] >> 5) + (a[2] >> 2));
}

} // namespace earthsiege2

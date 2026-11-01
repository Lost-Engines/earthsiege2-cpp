#pragma once
#include <cstdint>
#include <utility>
#include "resources/model.h"

namespace earthsiege2 {

auto wrap_word(int64_t value)->int16_t;
auto wrap_long(int64_t value)->int32_t;
auto fixed_multiply(int32_t a, int32_t b, unsigned int shift)->int32_t;
auto integrate(int32_t rate, int32_t delta)->int16_t;
auto countdown(int32_t value, int32_t delta)->int16_t;
auto countdown_long(int32_t value, int32_t delta)->int32_t;
auto approach(int32_t current, int32_t target, int32_t step)->std::pair<int16_t, int16_t>;
auto fast_distance(vec3<int32_t> const &delta)->int32_t;
auto fast_distance_2d(int32_t x, int32_t y)->int32_t;

} // namespace earthsiege2

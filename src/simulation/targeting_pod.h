#pragma once
#include <cstdint>
#include <optional>
#include <span>
namespace earthsiege2 {
struct targeting_pod {
  int16_t cursor{};
  int component{};
  int32_t decay{};
  void reset(bool herc);
  void cycle(std::span<int16_t const> occupied, bool herc = true);
  auto resolve(std::span<int16_t const> occupied, int damage, int16_t delta, bool herc = true)
      -> std::optional<int>;
};
} // namespace earthsiege2

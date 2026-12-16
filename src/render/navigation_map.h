#pragma once
#include <optional>
#include "render/framebuffer.h"
#include "resources/mission.h"
#include "simulation/terrain.h"
namespace earthsiege2 {
auto mission_map_bounds(mission_script const &script)->rectangle;
auto build_navigation_map(unsigned width, unsigned shift, bytes heights, rectangle bounds)->bitmap;
auto build_navigation_map(terrain const &ground, rectangle bounds)->bitmap;
struct map_placement {
  vec2<int32_t> corner{};
  vec2<int32_t> extent{};
  auto operator==(map_placement const &) const->bool = default;
};
auto place_navigation_map(rectangle bounds, vec2<int32_t> position, int32_t scale, int16_t heading,
                          vec2<int32_t> centre, std::optional<vec2<int32_t>> eye = std::nullopt)->map_placement;
void draw_navigation_map(framebuffer &frame, bitmap const &map, rectangle bounds, vec2<int32_t> position,
                         int32_t scale, int16_t heading, vec2<int32_t> centre,
                         std::optional<vec2<int32_t>> eye = std::nullopt);
} // namespace earthsiege2

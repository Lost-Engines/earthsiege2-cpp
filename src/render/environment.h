#pragma once
#include "render/framebuffer.h"
#include "resources/world.h"

namespace earthsiege2 {

struct sky_view {
  int16_t pitch{}, roll{};
  unsigned int scale{}, projection_shift{8};
  vec2<int32_t> centre{160, 120}, origin{};
  rectangle bounds{0, 0, 319, 239};
  raster_regions const *regions{};
};

void draw_sky(framebuffer &target, world_settings const &world, sky_view const &view);
auto palette_ranges(world_settings const &world)->std::vector<std::vector<vec2<int16_t>>>;
auto fog_slice(int32_t distance, int32_t visibility, unsigned int slices)->unsigned int;

} // namespace earthsiege2

#pragma once
#include "render/environment.h"

namespace earthsiege2 {

class distance_shading {
  world_settings world;
  std::vector<std::vector<vec2<int16_t>>> ranges;
  std::vector<std::vector<vec2<uint8_t>>> bindings;
public:
  distance_shading(world_settings settings, bytes types);
  auto band(int tag, int32_t distance, int32_t radius) const->size_t;
  auto selected_ranges(int tag, int32_t distance, int32_t radius) const->std::vector<std::array<int16_t, 3>>;
  void apply(palette &colours, int tag, int32_t distance, int32_t radius) const;
};

} // namespace earthsiege2

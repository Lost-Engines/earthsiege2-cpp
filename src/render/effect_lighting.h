#pragma once
#include "render/model_lighting.h"
#include "simulation/effect_motion.h"
#include <map>
namespace earthsiege2 {
// The original manager retains each renderer light between object draws.
class effect_lighting {
  std::map<uint64_t, light> cached;

public:
  auto retained(std::span<effect_light_source const> sources) -> std::vector<light>;
  auto select(std::span<effect_light_source const> sources, vec3<int32_t> const &position, int32_t radius)
      -> std::vector<light>;
};
} // namespace earthsiege2

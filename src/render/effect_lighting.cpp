#include "effect_lighting.h"
#include <algorithm>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto effect_lighting::select(std::span<effect_light_source const> sources, vec3<int32_t> const &position,
                             int32_t radius)->std::vector<light> {
  for(auto const &s : sources) {
    // A zero ramp skips selection, leaving this slot's previous renderer light.
    if(!s.intensity) {
      continue;
    }
    vec3<int32_t> offset;
    for(size_t i = 0; i < 3; ++i) {
      offset[i] = wrap_long(int64_t(position[i]) - s.position[i]);
    }
    int distance = fast_distance(offset);
    if(distance >= s.intensity * 62 * 32 / 10) {
      cached.erase(s.serial);
      continue;
    }
    int d = distance >> 5;
    bool far = d && direction_angle(d, radius >> 5) < 8000;
    light value{};
    if(far) {
      value.kind = light_kind::directional;
      value.intensity = (s.intensity * std::min(255, 15872 / d)) >> 8;
      for(size_t i = 0; i < 3; ++i) {
        value.direction[i] = wrap_word(wrap_long(int64_t(offset[i]) * 2048) / std::max(1, distance));
      }
    } else {
      value.kind = light_kind::positional;
      value.intensity = s.intensity;
      value.position = s.position;
      value.attenuation = 0;
      value.scale = 1984;
    }
    cached[s.serial] = value;
  }
  return retained(sources);
}
auto effect_lighting::retained(std::span<effect_light_source const> sources)->std::vector<light> {
  std::erase_if(cached, [&](auto const &p){
    return std::ranges::none_of(sources, [&](auto const &s){ return s.serial == p.first; });
  });
  std::vector<light> result;
  for(auto const &s : sources) {
    if(auto at = cached.find(s.serial); at != cached.end()) {
      result.push_back(at->second);
  }
    }
  return result;
}
} // namespace earthsiege2

#include "distance_shading.h"
#include <algorithm>
#include <numeric>
#include <stdexcept>
#include "simulation/fixed_math.h"

namespace earthsiege2 {

distance_shading::distance_shading(world_settings settings, bytes types)
  : world{std::move(settings)},
    ranges{palette_ranges(world)} {
  binary_reader file{types, "object shade bindings"};
  bindings.resize(file.integer<uint8_t>());
  auto const count{file.integer<uint8_t>()};
  for(unsigned int i{0}; i < count; ++i) {
    auto const tag{file.integer<uint8_t>()};
    auto const size{file.integer<uint8_t>()};
    if(tag >= bindings.size() || !bindings[tag].empty()) file.fail("invalid or duplicate object shade binding");
    for(unsigned int j{0}; j < size; ++j) {
      auto const ramp{file.integer<uint8_t>()};
      auto const column{file.integer<uint8_t>()};
      if(column >= ranges.size()) file.fail("object shade binding outside world columns");
      bindings[tag].push_back({ramp, column});
    }
  }
  file.require_end();
}

auto distance_shading::band(int tag, int32_t distance, int32_t radius) const->size_t {
  distance = std::max(0, distance);
  if(tag == 5) distance = std::max(0, wrap_long(static_cast<int64_t>(distance) + world.tail_longs[radius >= 5000]));
  auto const &thresholds{world.distance_bands[tag ? 0 : 1]};
  if(thresholds.empty()) return 0;
  size_t result{0};
  while(result + 1 < thresholds.size() && distance >= thresholds[result]) ++result;
  return result;
}

auto distance_shading::selected_ranges(int tag, int32_t distance, int32_t radius) const->std::vector<std::array<int16_t, 3>> {
  if(tag < 0 || static_cast<size_t>(tag) >= bindings.size()) throw std::out_of_range{"object shade tag"};
  std::vector<std::array<int16_t, 3>> selected;
  auto const row{band(tag, distance, radius)};
  for(auto const &[ramp, column] : bindings[tag]) {
    auto const &range{ranges.at(column).at(row)};
    selected.push_back({ramp, range[0], range[1]});
  }
  return selected;
}

void distance_shading::apply(palette &colours, int tag, int32_t distance, int32_t radius) const {
  for(auto const &[id, first, count] : selected_ranges(tag, distance, radius)) {
    if(first < 0 || count < 0 || first + count > 256) throw std::runtime_error{"distance shade range outside palette"};
    if(static_cast<size_t>(id) >= colours.shade_ramps.size()) colours.shade_ramps.resize(id + 1);
    auto &ramp{colours.shade_ramps[id]};
    ramp.resize(count);
    std::iota(ramp.begin(), ramp.end(), first);
  }
}

} // namespace earthsiege2

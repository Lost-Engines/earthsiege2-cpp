#include "sound_catalog.h"
#include "simulation/fixed_math.h"
namespace earthsiege2 {
sound_catalog::sound_catalog(std::span<attributed_string const> strings) {
  for(auto const &s : strings) {
    if(s.text.empty()) {
      break;
    }
    auto const &a{s.attributes};
    if(a.size() < 7) {
      throw std::runtime_error{"short sound catalog attributes"};
    }
    rows.push_back({s.text, a[0], a[1], a[4] == 255 ? 5 : a[4], a[5] == 255 ? 100 : a[5], a[6], a[2] != 0});
  }
}
auto sound_catalog::volume(int id) const->int {
  return enabled(id) ? fixed_multiply(at(id).volume, 65000, 16) * category_volume / 100 : 0;
}
auto sound_catalog::place(int id, vec3<int32_t> const &p, std::vector<sound_request> &output) const->bool {
  auto const &s{at(id)};
  int gain{0};
  if(enabled(id)) {
    int distance = fast_distance(p);
    int maximum = s.maximum * 1024;
    if(distance <= maximum) {
      gain = fixed_multiply(s.volume, 65000, 16);
      if(distance >= s.minimum * 1024) {
        gain = maximum ? wrap_long(int64_t(maximum - distance) * gain) / maximum : 0;
      }
    }
  }
  output.push_back({sound_operation::volume, id, gain * category_volume / 100});
  if(gain) {
    auto angle = uint16_t(direction_angle(p[0], p[1]));
    output.push_back({sound_operation::pan, id, uint16_t(angle < 32768 ? -2 * int(angle) : 2 * int(angle))});
  }
  // The native return tests the level before the category scale. A zero scale
  // can still start a silent voice and update its pan.
  return gain != 0;
}
auto sound_catalog::play(int id, std::optional<vec3<int32_t>> const &point, random_state &random) const
->std::vector<sound_request> {
  auto variations = at(id).variations;
  if(variations > 1) {
    id += random.bounded(int16_t(variations));
  }
  std::vector<sound_request> out;
  if(point) {
    if(!place(id, *point, out)) {
      return out;
    }
  } else {
    out.push_back({sound_operation::volume, id, volume(id)});
  }
  out.push_back({sound_operation::play, id, 0});
  return out;
}
} // namespace earthsiege2

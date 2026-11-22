#include "targeting_pod.h"
#include <array>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
void targeting_pod::reset(bool herc) {
  cursor = herc ? 0 : -1;
}
void targeting_pod::cycle(std::span<int16_t const> occupied, bool herc) {
  static std::array constexpr rotation{0, 4, 5, 7, 8, 9, 10};
  int count = herc ? int(rotation.size()) : int(occupied.size());
  int initial = cursor < 0 ? 0 : cursor;
  for(int i = count ? (initial + 1) % count : initial; i != initial; i = (i + 1) % count) {
    int id = herc ? rotation[i] : i;
    if(size_t(id) < occupied.size() && occupied[id]) {
      cursor = int16_t(i);
      component = id;
      return;
    }
  }
  cursor = -1;
  component = -1;
}
auto targeting_pod::resolve(std::span<int16_t const> occupied, int damage, int16_t delta, bool herc)
->std::optional<int> {
  if(cursor <= -1 || damage >= 155) {
    return {};
  }
  if(component < 0 || size_t(component) >= occupied.size() || !occupied[component]) {
    cycle(occupied, herc);
  }
  int result = component;
  if(damage > 104 && !(decay = countdown_long(decay, delta))) {
    decay = 5000;
    cursor = -1;
  }
  return result;
}
} // namespace earthsiege2

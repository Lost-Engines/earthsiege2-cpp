#pragma once
#include <array>
#include <functional>
#include <vector>
#include "simulation/joystick_input.h"
namespace earthsiege2 {
struct host_joystick {
  int id{0};
  std::vector<float> axes;
  std::vector<uint8_t> buttons;
  std::vector<uint8_t> hats;
  std::array<int, 4> axis_map{0, 1, 2, 3};
};
using joystick_source = std::function<std::vector<host_joystick>()>;
// The first two host devices reproduce the original primary/donor arrangement.
class joystick_device {
private:
  joystick_source source;
  std::vector<host_joystick> devices;
  void refresh();
  bool has_axis(size_t device, size_t role) const;

public:
  explicit joystick_device(joystick_source source = {});
  auto capabilities()->joystick_capabilities;
  auto poll()->joystick_sample;
};
auto held_axis_keys(uint8_t const *keys, bool razor, bool enabled = true)->std::array<bool, 14>;
} // namespace earthsiege2

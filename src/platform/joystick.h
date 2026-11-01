#pragma once
#include "simulation/joystick_input.h"
#include <SDL.h>
namespace earthsiege2 {
// The first two SDL devices reproduce the original primary/donor arrangement.
class joystick_device {
  std::array<SDL_Joystick *, 2> devices{};
  bool owns_subsystem{};
  std::array<std::array<int, 4>, 2> axes{};
  void refresh();

public:
  joystick_device();
  ~joystick_device();
  joystick_device(joystick_device const &) = delete;
  auto operator=(joystick_device const &) -> joystick_device & = delete;
  auto capabilities() -> joystick_capabilities;
  auto poll() -> joystick_sample;
};
auto held_axis_keys(Uint8 const *keys, bool razor, bool enabled = true) -> std::array<bool, 14>;
} // namespace earthsiege2

#pragma once
#include <optional>
#include <string_view>
#include "simulation/device_input.h"
#include "simulation/preferences.h"
namespace earthsiege2 {
struct joystick_sample {
  std::array<int32_t, 4> axes{};
  std::array<uint8_t, 8> buttons{};
  std::array<uint8_t, 4> hat{};
};
auto joystick_response(uint16_t raw)->int16_t;
struct keyjoy_settings {
  bool tilt{false};
  bool backturn{false};
  bool missile{false};
  bool rudder{false};
};
auto read_keyjoy(std::string_view text)->keyjoy_settings;
struct input_context {
  bool razor{false};
  bool camera{false};
  bool missile{false};
  keyjoy_settings reverse;
};
// Persistent latches belong to the input device, including while a modal panel is open.
class joystick_input {
public:
  std::array<input_latch, 8> latches{};
  std::array<int, 2> camera_axes{0, 1};
  int keyboard_hold{0};
  void latch(int button, bool held = true);
  void enter_modal();
  auto steering_latch(bool camera, bool missile) const->input_latch;
  auto build(std::span<bool const, 14> keys, uint8_t keyboard_buttons, joystick_sample stick,
             joystick_capabilities capabilities, game_options const &options, input_context context)
->device_input;
  auto action(device_input const &input, game_options const &options, bool razor)->std::optional<int>;
};
// Return the exact byte span to save after first-time joystick configuration.
auto initialise_joystick_options(game_options &options, bool present)->std::vector<int>;
} // namespace earthsiege2

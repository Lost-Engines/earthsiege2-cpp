#pragma once
#include <array>
#include <cstdint>
namespace earthsiege2 {
// Status -1 is the objectives panel; 0/1 are the small pause/exit panels.
struct alert_panel_state {
  int status{0};
  int count{0};
  int focus{0};
  int close{0};
  int pending{0};
  std::array<int, 2> states{};
  std::array<uint32_t, 2> flashes{};
  explicit alert_panel_state(int status);
  void click(int row);
  void press(int row, uint32_t now);
  // Returns the joystick button to latch, or -1 for keyboard input.
  auto event(uint16_t command, bool trigger, bool second, uint32_t now)->int;
  void present(uint32_t now);
};
} // namespace earthsiege2

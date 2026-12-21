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
  uint32_t refresh_after;
  explicit alert_panel_state(int status, uint32_t now = 0);
  void click(int row, uint32_t now);
  void press(int row, uint32_t now);
  // Returns the joystick button to latch, or -1 for keyboard input.
  auto event(uint16_t command, bool trigger, bool second, uint32_t now)->int;
  // Advance button state on every poll. Only paint when the display timer expires.
  auto present(uint32_t now)->bool;
};
} // namespace earthsiege2

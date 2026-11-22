#pragma once
#include <array>
#include <cstdint>
#include <GLFW/glfw3.h>
namespace earthsiege2 {
// Native command words use PC set-1 codes; GLFW keycodes are independent of those.
inline auto replay_key(uint16_t command)->int {
  std::array<int, 89> constexpr keys{
      GLFW_KEY_UNKNOWN, GLFW_KEY_ESCAPE, GLFW_KEY_1, GLFW_KEY_2,
      GLFW_KEY_3, GLFW_KEY_4, GLFW_KEY_5, GLFW_KEY_6,
      GLFW_KEY_7, GLFW_KEY_8, GLFW_KEY_9, GLFW_KEY_0,
      GLFW_KEY_MINUS, GLFW_KEY_EQUAL, GLFW_KEY_BACKSPACE, GLFW_KEY_TAB,
      GLFW_KEY_Q, GLFW_KEY_W, GLFW_KEY_E, GLFW_KEY_R,
      GLFW_KEY_T, GLFW_KEY_Y, GLFW_KEY_U, GLFW_KEY_I,
      GLFW_KEY_O, GLFW_KEY_P, GLFW_KEY_LEFT_BRACKET, GLFW_KEY_RIGHT_BRACKET,
      GLFW_KEY_ENTER, GLFW_KEY_LEFT_CONTROL, GLFW_KEY_A, GLFW_KEY_S,
      GLFW_KEY_D, GLFW_KEY_F, GLFW_KEY_G, GLFW_KEY_H,
      GLFW_KEY_J, GLFW_KEY_K, GLFW_KEY_L, GLFW_KEY_SEMICOLON,
      GLFW_KEY_APOSTROPHE, GLFW_KEY_GRAVE_ACCENT, GLFW_KEY_LEFT_SHIFT, GLFW_KEY_BACKSLASH,
      GLFW_KEY_Z, GLFW_KEY_X, GLFW_KEY_C, GLFW_KEY_V,
      GLFW_KEY_B, GLFW_KEY_N, GLFW_KEY_M, GLFW_KEY_COMMA,
      GLFW_KEY_PERIOD, GLFW_KEY_SLASH, GLFW_KEY_RIGHT_SHIFT, GLFW_KEY_KP_MULTIPLY,
      GLFW_KEY_LEFT_ALT, GLFW_KEY_SPACE, GLFW_KEY_CAPS_LOCK, GLFW_KEY_F1,
      GLFW_KEY_F2, GLFW_KEY_F3, GLFW_KEY_F4, GLFW_KEY_F5,
      GLFW_KEY_F6, GLFW_KEY_F7, GLFW_KEY_F8, GLFW_KEY_F9,
      GLFW_KEY_F10, GLFW_KEY_NUM_LOCK, GLFW_KEY_SCROLL_LOCK, GLFW_KEY_KP_7,
      GLFW_KEY_KP_8, GLFW_KEY_KP_9, GLFW_KEY_KP_SUBTRACT, GLFW_KEY_KP_4,
      GLFW_KEY_KP_5, GLFW_KEY_KP_6, GLFW_KEY_KP_ADD, GLFW_KEY_KP_1,
      GLFW_KEY_KP_2, GLFW_KEY_KP_3, GLFW_KEY_KP_0, GLFW_KEY_KP_DECIMAL,
      GLFW_KEY_UNKNOWN, GLFW_KEY_UNKNOWN, GLFW_KEY_UNKNOWN, GLFW_KEY_F11,
      GLFW_KEY_F12
  };
  auto code = command & 0x41ff;
  // Modifier banks are handled by the caller. Releases and unknown codes do nothing.
  code &= ~0x400;
  return code < keys.size() ? keys[code] : GLFW_KEY_UNKNOWN;
}
inline auto input_command(int key, bool alt, bool ctrl)->uint16_t {
  // The extended arrow keys share the original keypad command words.
  switch(key) {
  case GLFW_KEY_UP:
    key = GLFW_KEY_KP_8;
    break;
  case GLFW_KEY_DOWN:
    key = GLFW_KEY_KP_2;
    break;
  case GLFW_KEY_LEFT:
    key = GLFW_KEY_KP_4;
    break;
  case GLFW_KEY_RIGHT:
    key = GLFW_KEY_KP_6;
    break;
  case GLFW_KEY_KP_ENTER:
    key = GLFW_KEY_ENTER;
    break;
  default:
    break;
  }
  if(key != GLFW_KEY_UNKNOWN) {
    for(uint16_t code{1}; code < 89; ++code) {
      if(replay_key(code) == key) {
        return code | (alt ? 0x200 : 0) | (ctrl ? 0x400 : 0);
      }
    }
  }
  return 0;
}
} // namespace earthsiege2

#pragma once
#include <SDL.h>
#include <array>
namespace earthsiege2 {
// Native command words use PC set-1 codes; SDL keycodes are independent of those.
inline auto replay_key(uint16_t command) -> SDL_Keycode {
  constexpr std::array<SDL_Keycode, 89> keys{SDLK_UNKNOWN,     SDLK_ESCAPE,
                                             SDLK_1,           SDLK_2,
                                             SDLK_3,           SDLK_4,
                                             SDLK_5,           SDLK_6,
                                             SDLK_7,           SDLK_8,
                                             SDLK_9,           SDLK_0,
                                             SDLK_MINUS,       SDLK_EQUALS,
                                             SDLK_BACKSPACE,   SDLK_TAB,
                                             SDLK_q,           SDLK_w,
                                             SDLK_e,           SDLK_r,
                                             SDLK_t,           SDLK_y,
                                             SDLK_u,           SDLK_i,
                                             SDLK_o,           SDLK_p,
                                             SDLK_LEFTBRACKET, SDLK_RIGHTBRACKET,
                                             SDLK_RETURN,      SDLK_LCTRL,
                                             SDLK_a,           SDLK_s,
                                             SDLK_d,           SDLK_f,
                                             SDLK_g,           SDLK_h,
                                             SDLK_j,           SDLK_k,
                                             SDLK_l,           SDLK_SEMICOLON,
                                             SDLK_QUOTE,       SDLK_BACKQUOTE,
                                             SDLK_LSHIFT,      SDLK_BACKSLASH,
                                             SDLK_z,           SDLK_x,
                                             SDLK_c,           SDLK_v,
                                             SDLK_b,           SDLK_n,
                                             SDLK_m,           SDLK_COMMA,
                                             SDLK_PERIOD,      SDLK_SLASH,
                                             SDLK_RSHIFT,      SDLK_KP_MULTIPLY,
                                             SDLK_LALT,        SDLK_SPACE,
                                             SDLK_CAPSLOCK,    SDLK_F1,
                                             SDLK_F2,          SDLK_F3,
                                             SDLK_F4,          SDLK_F5,
                                             SDLK_F6,          SDLK_F7,
                                             SDLK_F8,          SDLK_F9,
                                             SDLK_F10,         SDLK_NUMLOCKCLEAR,
                                             SDLK_SCROLLLOCK,  SDLK_KP_7,
                                             SDLK_KP_8,        SDLK_KP_9,
                                             SDLK_KP_MINUS,    SDLK_KP_4,
                                             SDLK_KP_5,        SDLK_KP_6,
                                             SDLK_KP_PLUS,     SDLK_KP_1,
                                             SDLK_KP_2,        SDLK_KP_3,
                                             SDLK_KP_0,        SDLK_KP_PERIOD,
                                             SDLK_UNKNOWN,     SDLK_UNKNOWN,
                                             SDLK_UNKNOWN,     SDLK_F11,
                                             SDLK_F12};
  auto code = command & 0x41ff;
  // Modifier banks are handled by the caller. Releases and unknown codes do nothing.
  code &= ~0x400;
  return code < keys.size() ? keys[code] : SDLK_UNKNOWN;
}
inline auto input_command(SDL_Keycode key, bool alt, bool ctrl) -> uint16_t {
  // The extended arrow keys share the original keypad command words.
  switch(key) {
  case SDLK_UP: key = SDLK_KP_8; break;
  case SDLK_DOWN: key = SDLK_KP_2; break;
  case SDLK_LEFT: key = SDLK_KP_4; break;
  case SDLK_RIGHT: key = SDLK_KP_6; break;
  case SDLK_KP_ENTER: key = SDLK_RETURN; break;
  default: break;
  }
  if(key != SDLK_UNKNOWN)
    for(uint16_t code = 1; code < 89; ++code)
      if(replay_key(code) == key)
        return code | (alt ? 0x200 : 0) | (ctrl ? 0x400 : 0);
  return 0;
}
} // namespace earthsiege2

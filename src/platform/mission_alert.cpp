#include "mission_alert.h"
namespace earthsiege2 {
auto show_mission_alert(window &display, alert_art const &art, framebuffer const &background,
                        palette const &colours, int status, bool &closed,
                        std::optional<std::vector<std::string>> const &text,
                        std::function<device_input()> const &poll_input,
                        std::function<void(int)> const &latch, demo_playback *demo) -> int {
  alert_panel_state state{status};
  auto saved_pointer = display.pointer_position();
  auto focus = [&] {
    auto b = art.button(state, state.focus);
    display.move_pointer((b.left + b.right) / 2, (b.top + b.bottom) / 2);
  };
  focus();
  int down = -1;
  demo_mouse_scope mouse{demo, [&](recorded_mouse const &e) {
                           display.move_pointer(e.position[0], e.position[1]);
                           if(e.down & 1)
                             down = art.hit(state, e.position[0], e.position[1]);
                           if(e.up & 3) {
                             int up = art.hit(state, e.position[0], e.position[1]);
                             if(up >= 0 && (up == down || (e.up & 2)))
                               state.click(up);
                             down = -1;
                           }
                         }};
  while(!closed && !state.close && !(demo && demo->stopped())) {
    uint16_t command{};
    SDL_Event event;
    while(display.poll(event)) {
      if(demo) {
        if(event.type == SDL_QUIT || event.type == SDL_KEYDOWN)
          demo->cancel();
        continue;
      }
      if(event.type == SDL_QUIT) {
        closed = true;
        break;
      }
      if(event.type == SDL_KEYDOWN) {
        switch(event.key.keysym.sym) {
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
          command = 28;
          break;
        case SDLK_ESCAPE:
          command = 1;
          break;
        case SDLK_TAB:
          command = 15;
          break;
        case SDLK_INSERT:
        case SDLK_KP_0:
          command = 0x52;
          break;
        default:
          break;
        }
        if(command) {
          if(event.key.keysym.mod & KMOD_CTRL)
            command |= 0x400;
          if(event.key.keysym.mod & KMOD_ALT)
            command |= 0x200;
          break;
        }
      }
      if(event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        auto p = display.pointer_position();
        down = art.hit(state, p[0], p[1]);
      }
      if(event.type == SDL_MOUSEBUTTONUP &&
         (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT)) {
        auto p = display.pointer_position();
        int up = art.hit(state, p[0], p[1]);
        if(up >= 0 && (up == down || event.button.button == SDL_BUTTON_RIGHT))
          state.click(up);
        down = -1;
      }
    }
    if(closed)
      break;
    if(!state.close) {
      auto device = poll_input ? poll_input() : device_input{};
      if(demo) {
        if(demo->stopped())
          break;
        command = device.command;
      }
      auto old_focus = state.focus;
      int button = state.event(command, device.trigger, device.buttons[1], uint32_t(SDL_GetTicks64() >> 4));
      if(button >= 0 && latch)
        latch(button);
      if(old_focus != state.focus || button == 1 || command == 15 || command == 0x52)
        focus();
    }
    state.present(uint32_t(SDL_GetTicks64() >> 4));
    auto frame = background;
    auto p = display.pointer_position();
    art.paint(frame, state, text, down >= 0 && art.hit(state, p[0], p[1]) == down ? down : -1);
    display.present(frame, colours);
    if(!state.close && !demo)
      SDL_Delay(8);
  }
  display.move_pointer(saved_pointer[0], saved_pointer[1]);
  return closed || (demo && demo->stopped()) ? -1 : status < 0 ? 0 : state.close & 1;
}
} // namespace earthsiege2

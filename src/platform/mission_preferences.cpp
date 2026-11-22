#include "mission_preferences.h"
namespace earthsiege2 {
void show_mission_preferences(window &display, resource_store const &resources, game_options &options,
                              std::filesystem::path const &file, bool razor, bool sound, bool voice,
                              std::function<void(framebuffer &, palette &)> const &background,
                              std::function<void()> const &apply, bool &closed,
                              joystick_capabilities capabilities,
                              std::function<device_input()> const &poll_input,
                              std::function<void(int)> const &latch, demo_playback *demo) {
  preferences_art art{resources};
  preference_panel_state prefs{options, sound, voice};
  framebuffer frame;
  palette colours;
  auto original_pointer = display.pointer_position();
  auto focus = [&](int row, bool controls){
    auto r = controls ? art.control_button(row) : art.preference_button(row);
    display.move_pointer((r.left + r.right) / 2, (r.top + r.bottom) / 2);
  };
  auto events = [&](auto &state, bool controls, int &down, std::array<uint64_t, 14> &flashes){
    demo_mouse_scope mouse{demo, [&](recorded_mouse const &e){
                             display.move_pointer(e.position[0], e.position[1]);
                             int row = art.hit(e.position[0], e.position[1], controls);
                             if(row >= 0 && state.states[row] == 2) {
                               row = -1;
                             }
                             if(e.down & 1) {
                               down = row;
                             }
                             if(e.up & 3) {
                               if(row >= 0 && (row == down || (e.up & 2))) {
                                 state.click(row, e.up & 2);
                                 apply();
                               }
                               down = -1;
                             }
                           }};
    auto key_press = [&](uint16_t code){
      code &= 0x47ff;
      if(code == 15 || code == 0x52) {
        state.focus = (state.focus + 1) % int(state.states.size());
        focus(state.focus, controls);
      } else if(code == 28 || code == 1) {
        int row = code == 1 ? int(state.states.size()) - 1 : state.focus;
        if(state.states[row] != 2) {
          state.click(row);
          state.states[row] = 1;
          flashes[row] = ticks() + 160;
          apply();
        }
      }
    };
    window_event event;
    while(display.poll(event)) {
      if(demo) {
        if(event.type == event_type::close || event.type == event_type::key_down) {
          demo->cancel();
        }
        continue;
      }
      if(event.type == event_type::close) {
        closed = true;
        break;
      }
      if(event.type == event_type::key_down) {
        auto key = event.key;
        if(key == GLFW_KEY_TAB || key == GLFW_KEY_INSERT || key == GLFW_KEY_KP_0) {
          state.focus = (state.focus + 1) % int(state.states.size());
          focus(state.focus, controls);
        } else if(key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER || key == GLFW_KEY_ESCAPE) {
          int row = key == GLFW_KEY_ESCAPE ? int(state.states.size()) - 1 : state.focus;
          if(state.states[row] != 2) {
            state.click(row);
            state.states[row] = 1;
            flashes[row] = ticks() + 160;
            apply();
          }
        }
      }
      if(event.type == event_type::button_down && event.button == GLFW_MOUSE_BUTTON_LEFT) {
        auto p = display.pointer_position();
        down = art.hit(p[0], p[1], controls);
        if(down >= 0 && state.states[down] == 2) {
          down = -1;
        }
      }
      if(event.type == event_type::button_up &&
         (event.button == GLFW_MOUSE_BUTTON_LEFT || event.button == GLFW_MOUSE_BUTTON_RIGHT)) {
        auto p = display.pointer_position();
        int up = art.hit(p[0], p[1], controls);
        if(up >= 0 && (up == down || event.button == GLFW_MOUSE_BUTTON_RIGHT)) {
          state.click(up, event.button == GLFW_MOUSE_BUTTON_RIGHT);
          apply();
        }
        down = -1;
      }
      if(state.done) {
        break;
      }
    }
    if(poll_input && !state.done) {
      auto device = poll_input();
      if(demo) {
        if(demo->stopped()) {
          return;
        }
        key_press(device.command);
      }
      int press = -1;
      if(controls) {
        device.buttons[0] = device.trigger;
        for(int i = 0; i < 8; ++i) {
          if(device.buttons[i]) {
            if(i < capabilities.buttons) {
              press = i + 4;
            }
            latch(i);
            break;
          }
        }
      } else if(device.trigger) {
        press = state.focus;
        latch(0);
      } else if(device.buttons[1]) {
        state.focus = (state.focus + 1) % int(state.states.size());
        focus(state.focus, controls);
        latch(1);
      }
      if(press >= 0 && state.states[press] != 2) {
        state.click(press);
        state.states[press] = 1;
        flashes[press] = ticks() + 160;
        apply();
      }
    }
    for(size_t i = 0; i < state.states.size(); ++i) {
      if(flashes[i] && ticks() >= flashes[i]) {
        // The original timer writes normal state, even if another row now owns the highlight.
        state.states[i] = 0;
        flashes[i] = 0;
      }
    }
  };
  focus(0, false);
  int down = -1;
  std::array<uint64_t, 14> flashes{};
  while(!closed && !prefs.done && !(demo && demo->stopped())) {
    events(prefs, false, down, flashes);
    if(closed || prefs.done) {
      break;
    }
    background(frame, colours);
    auto p = display.pointer_position();
    art.paint(frame, options, prefs, art.hit(p[0], p[1], false) == down ? down : -1);
    if(prefs.controls_requested) {
      auto frozen = frame;
      auto saved_pointer = display.pointer_position();
      controls_panel_state controls{options, razor, capabilities};
      if(latch) {
        for(int i = 0; i < 4; ++i) {
          latch(i);
      }
        }
      int child_down = -1;
      std::array<uint64_t, 14> child_flashes{};
      if(demo && poll_input) {
        static_cast<void>(poll_input());
      }
      focus(0, true);
      while(!closed && !controls.done && !(demo && demo->stopped())) {
        events(controls, true, child_down, child_flashes);
        frame = frozen;
        auto p = display.pointer_position();
        art.paint(frame, options, controls, art.hit(p[0], p[1], true) == child_down ? child_down : -1);
        display.present(frame, colours);
        if(!demo) {
          sleep_ms(8);
        }
      }
      auto indices = controls.saved_indices();
      if(!indices.empty()) {
        save_selected_options(file, options, indices);
      }
      display.move_pointer(saved_pointer[0], saved_pointer[1]);
      prefs.controls_returned();
      focus(10, false);
      down = -1;
    } else {
      display.present(frame, colours);
    }
    if(!demo) {
      sleep_ms(8);
    }
  }
  save_selected_options(file, options, preference_indices);
  apply();
  display.move_pointer(original_pointer[0], original_pointer[1]);
}
} // namespace earthsiege2

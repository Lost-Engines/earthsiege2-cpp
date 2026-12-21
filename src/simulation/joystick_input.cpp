#include "joystick_input.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <numeric>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto joystick_response(uint16_t raw)->int16_t {
  int value = (int(raw) * 256) / 65535 - 128;
  int extent = std::max(0, std::abs(value) - 25);
  int scaled = extent * extent * (65536 / 41) >> 16;
  return int16_t(value < 0 ? -scaled : scaled);
}
auto read_keyjoy(std::string_view text)->keyjoy_settings {
  keyjoy_settings result;
  auto clean{[](std::string_view s){
    std::string value;
    for(unsigned char c : s) {
      if(!std::isspace(c)) {
        value += char(std::tolower(c));
      }
    }
    return value;
  }};
  bool section{false};
  while(!text.empty()) {
    auto end = text.find_first_of("\n\x1a");
    auto line = text.substr(0, end);
    text = end == text.npos ? std::string_view{} : text.substr(end + 1);
    line = line.substr(0, line.find(';'));
    auto normalized = clean(line);
    if(normalized.starts_with('[')) {
      section = normalized == "[keyjoy]";
    }
    if(!section) {
      continue;
    }
    auto equal = normalized.find('=');
    if(equal == normalized.npos) {
      continue;
    }
    bool reverse = normalized.substr(equal + 1) == "reverse";
    auto name = normalized.substr(0, equal);
    if(name == "tilt") {
      result.tilt = reverse;
    }
    if(name == "backturn") {
      result.backturn = reverse;
    }
    if(name == "missile") {
      result.missile = reverse;
    }
    if(name == "rudder") {
      result.rudder = reverse;
    }
  }
  return result;
}
void joystick_input::latch(int button, bool held) {
  if(button >= 0 && button < 8) {
    latches[button] = {true, held};
  }
}
void joystick_input::enter_modal() {
  for(int i{0}; i < 4; ++i) {
    latch(i);
  }
}
auto joystick_input::steering_latch(bool camera, bool missile) const->input_latch {
  // DBSIM 1.1 at 0x45b5b8 routes the first axis pair directly to cameras
  // and guided missiles, even while a dialog's trigger latch is still set.
  return camera || missile ? input_latch{} : latches[0];
}
auto joystick_input::build(std::span<bool const, 14> keys, uint8_t keyboard_buttons, joystick_sample stick,
                           joystick_capabilities cap, game_options const &options, input_context context)
->device_input {
  auto key = keyboard_axes(keys);
  int base = context.razor ? 25 : 13;
  int stick_mode = cap.present ? options[base] : 0;
  int lever_mode = cap.present && cap.throttle ? options[base + 1] : 0;
  int rudder_mode = cap.present && cap.rudder ? options[base + 2] : 0;
  std::array<int, 4> first{-1, -1, -1, -1};
  std::array<int, 4> second{-1, -1, -1, -1};
  auto bind{[&](int source, int destination){
    (first[destination] < 0 ? first[destination] : second[destination]) = source;
  }};
  if(stick_mode == 1 || stick_mode == 2) {
    int destination = (stick_mode - 1) * 2;
    bind(0, destination);
    bind(1, destination + 1);
    if(context.razor && stick_mode == 2) {
      stick.axes[1] = -stick.axes[1];
    }
  } else if(!stick_mode) {
    stick.axes[0] = stick.axes[1] = 0;
  }
  if(cap.present && cap.throttle) {
    if(context.razor) {
      stick.axes[2] = -stick.axes[2];
    }
    if(lever_mode == 1 || lever_mode == 2) {
      bind(2, (lever_mode - 1) * 2 + 1);
    } else if(!lever_mode) {
      stick.axes[2] = 0;
    }
  }
  if(cap.present && cap.rudder) {
    if(rudder_mode == 1 || rudder_mode == 2) {
      bind(3, (rudder_mode - 1) * 2);
    } else if(!rudder_mode) {
      stick.axes[3] = 0;
    }
  }
  if(context.missile) {
    keyboard_hold = 1;
  }
  if(latches[0].enabled && latches[0].held && keyboard_hold == 1) {
    keyboard_hold = 2;
  } else if(!latches[0].enabled) {
    keyboard_hold = 0;
  }
  if(keyboard_hold) {
    key[0] = key[1] = 0;
  }
  if(context.camera || context.missile) {
    if(context.missile && !context.reverse.missile) {
      key[1] = wrap_word(-int(key[1]));
    }
    for(int i{0}; i < 2; ++i) {
      if(stick.axes[i]) {
        key[i] = wrap_word(stick.axes[i]);
        stick.axes[i] = 0;
      }
    }
    key[2] = key[3] = 0;
    if(!cap.present || !cap.throttle) {
      stick.axes[2] = stick.axes[3] = 0;
    }
  } else if(stick_mode == 1) {
    if(key[0]) {
      key[2] = key[0];
      key[0] = 0;
    }
    if(key[1]) {
      key[3] = wrap_word(-int(key[1]));
      key[1] = 0;
    }
  }
  // Any assigned throttle suppresses keyboard tilt, regardless of its destination.
  if(cap.present && cap.throttle && lever_mode) {
    key[3] = 0;
  }
  if(context.reverse.tilt) {
    key[3] = wrap_word(-int(key[3]));
  }
  if(cap.present && cap.rudder && context.reverse.rudder) {
    stick.axes[3] = -stick.axes[3];
  }
  device_input out;
  for(int i{0}; i < 4; ++i) {
    int source = second[i] >= 0 && stick.axes[second[i]] ? second[i] : first[i];
    out.axes[i] = source >= 0 && stick.axes[source] ? wrap_word(stick.axes[source]) : key[i];
  }
  out.hat = stick.hat;
  int hat_mode = options[base + 3];
  if(hat_mode == 2) {
    if(out.hat[0]) {
      out.axes[3] = 192;
    } else if(out.hat[1]) {
      out.axes[3] = -192;
    } else if(out.hat[3]) {
      out.axes[2] = 192;
    } else if(out.hat[2]) {
      out.axes[2] = -192;
    }
  }
  if(hat_mode == 0 || hat_mode == 2) {
    out.hat = {};
  }
  out.buttons = stick.buttons;
  for(int i{0}; i < 2; ++i) {
    out.buttons[i] |= (keyboard_buttons >> i) & 1;
  }
  for(int i{0}; i < 8; ++i) {
    if(latches[i].enabled) {
      if(bool(out.buttons[i]) == latches[i].held) {
        out.buttons[i] = !latches[i].held;
      } else {
        latches[i].enabled = false;
      }
    }
  }
  out.trigger = keyboard_buttons & 1;
  for(int i{0}; i < 8; ++i) {
    if(options[17 + i] == 1) {
      out.trigger = out.buttons[i];
      out.buttons[i] = 0;
      break;
    }
  }
  int pair = !context.camera && !context.missile && stick_mode == 2 ? 2 : 0;
  camera_axes = {pair, pair + 1};
  auto const steering = steering_latch(context.camera, context.missile);
  if(steering.enabled && steering.held) {
    out.axes[pair] = out.axes[pair + 1] = 0;
  }
  if(context.reverse.backturn && out.axes[1] > 0) {
    out.axes[0] = wrap_word(-int(out.axes[0]));
  }
  return out;
}
auto joystick_input::action(device_input const &input, game_options const &options, bool razor)
->std::optional<int> {
  // The native de-duplication table indexes the pressed byte, so only the first
  // pressed row is dispatched, even when that row has no action.
  for(int i{0}; i < 8; ++i) {
    if(input.buttons[i]) {
      latch(i);
      return options[(razor ? 29 : 17) + i];
    }
  }
  return {};
}
auto initialise_joystick_options(game_options &options, bool present)->std::vector<int> {
  if(!present) {
    if(options[12]) {
      std::fill_n(options.begin() + 13, 12, 0);
    }
    return {};
  }
  if(options[12]) {
    return {};
  }
  std::array<uint8_t, 12> constexpr walking{1, 0, 2, 2, 1, 2, 4, 6, 18, 19, 9, 10};
  std::array<uint8_t, 12> constexpr flying{1, 0, 2, 2, 1, 2, 13, 14, 18, 19, 9, 10};
  std::copy(walking.begin(), walking.end(), options.begin() + 13);
  std::copy(flying.begin(), flying.end(), options.begin() + 25);
  options[12] = 1;
  std::vector<int> indices(25);
  std::iota(indices.begin(), indices.end(), 12);
  return indices;
}
} // namespace earthsiege2

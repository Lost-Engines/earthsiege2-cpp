#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include "platform/input_codes.h"
#include "platform/joystick.h"
#include "platform/viewport.h"
#include "platform/window.h"
namespace es = earthsiege2;
namespace {
void require(bool condition, char const *message) {
  if(!condition) throw std::runtime_error{message};
}
} // anonymous namespace
int main() try {
  auto const area{es::viewport::fit(1500, 1000)};
  require(area.width == 1280 && area.height == 960 && area.x == 110 && area.y == 20, "square pixels and centred borders");
  for(int height : {200, 240, 480}) {
    for(int scale : {1, 2, 3}) {
      auto const v{es::viewport::fit(2000, 1500, 320, height)};
      for(auto p : {std::array{0, 0}, std::array{159, height / 2}, std::array{319, height - 1}}) {
        auto const physical{v.cursor(p[0], p[1], 2000 / scale, 1500 / scale, 2000, 1500)};
        require(v.logical(physical[0], physical[1], 2000 / scale, 1500 / scale, 2000, 1500) == p, "HiDPI cursor round trip");
      }
    }
  }
  require(area.relative(6, -4, 1500, 1000, 1500, 1000) == std::array{3.0, -2.0}, "relative motion follows canvas scale");
  require(area.relative(3, -2, 750, 500, 1500, 1000) == std::array{3.0, -2.0}, "HiDPI relative motion");
  auto const small{es::viewport::fit(320, 240)};
  require(small.width == 320 && small.height == 240, "undersized framebuffer fitting");
  require(area.logical(0, 0, 1500, 1000, 1500, 1000)[0] < 0, "border clicks must stay outside the canvas");
  require(es::replay_key(0x20) == GLFW_KEY_D && es::replay_key(0x220) == GLFW_KEY_D, "recorded command mapping");
  require(es::input_command(GLFW_KEY_D, true, true) == 0x620, "native modifier command banks");
  require(es::input_command(GLFW_KEY_UP, false, false) == 0x48, "extended arrows retain keypad commands");
  require(es::input_command(GLFW_KEY_KP_ENTER, false, false) == 28, "keypad enter command");
  es::window display{1, true};
  display.post_event({
    .type = es::event_type::key_down,
    .key = GLFW_KEY_SPACE
  });
  display.post_event({
    .type = es::event_type::key_down,
    .key = GLFW_KEY_UP
  });
  require(display.keyboard()[GLFW_KEY_SPACE] && es::held_axis_keys(display.keyboard().data(), false)[1], "held keyboard state");
  display.post_event({
    .type = es::event_type::focus,
    .focused = false
  });
  require(!display.keyboard()[GLFW_KEY_SPACE] && !display.keyboard()[GLFW_KEY_UP], "focus loss releases held inputs");
  display.move_pointer(123, 234);
  require(display.pointer_position() == std::array{123, 234}, "headless modal cursor positioning");
  es::window_event event;
  require(display.poll(event) && event.key == GLFW_KEY_SPACE, "queued event order");
  require(display.poll(event) && event.key == GLFW_KEY_UP, "second queued event");
  require(display.poll(event) && event.type == es::event_type::focus && !display.poll(event), "queue exhaustion");
  std::vector<es::host_joystick> hardware{{
    .id = 3,
    .axes = {0, 0, 1, -1},
    .buttons = {0},
    .axis_map = {0, 1, 3, 2}
  }};
  es::joystick_device device{[&]{return hardware;}};
  require(device.poll().axes == std::array<int32_t, 4>{0, 0, -258, 258}, "named throttle and rudder mapping");
  hardware[0].axes[0] = std::numeric_limits<float>::quiet_NaN();
  hardware[0].axes[1] = 2;
  require(device.poll().axes[0] == 0 && device.poll().axes[1] == 258, "nonfinite and out-of-range axes");
  hardware[0].axes = {0, 0};
  require(!device.capabilities().throttle && !device.capabilities().rudder, "missing named axes");
  std::cout << "Viewport, HiDPI input, native commands, focus and joystick roles pass\n";
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}

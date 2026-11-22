#include <iostream>
#include <stdexcept>
#include <GLFW/glfw3.h>
#include "platform/joystick.h"
namespace earthsiege2 {
namespace {
void require(bool value, char const *message) {
  if(!value) {
    throw std::runtime_error{message};
  }
}
} // anonymous namespace
int run_test() try {
  {
    std::vector<host_joystick> hardware;
    joystick_device device{[&]{return hardware;}};
    require(!device.capabilities().present, "test requires no physical joystick");
    hardware = {{
      .id = 0,
      .axes = {0, 0},
      .buttons = {0, 0},
      .hats = {0}
    },
                {
                  .id = 1,
                  .axes = {0, 0},
                  .buttons = {0, 0, 0, 0}
                }};
    auto cap = device.capabilities();
    require(cap.present && cap.buttons == 6 && cap.throttle && cap.rudder && cap.hat, "merged capabilities");
    hardware[0].axes[0] = 1;
    hardware[0].axes[1] = -1;
    hardware[1].axes[0] = -1;
    hardware[1].axes[1] = 1;
    hardware[0].buttons[1] = 1;
    hardware[1].buttons[0] = 1;
    hardware[0].hats[0] = GLFW_HAT_RIGHT;
    auto sample = device.poll();
    require(sample.axes == std::array<int32_t, 4>{258, -258, -258, 258}, "donor axes or response");
    require(sample.buttons == std::array<uint8_t, 8>{0, 1, 1, 0, 0, 0, 0, 0}, "merged buttons");
    require(sample.hat == std::array<uint8_t, 4>{0, 0, 0, 1}, "hat orientation");
    hardware[0].hats[0] = GLFW_HAT_RIGHT_UP;
    require(device.poll().hat == std::array<uint8_t, 4>{}, "diagonal POV accepted");
    auto options = default_options();
    auto saved = initialise_joystick_options(options, true);
    require(saved.size() == 25 && saved.front() == 12 && saved.back() == 36, "first joystick save span");
    joystick_input binding;
    std::array<bool, 14> keys{};
    auto input = binding.build(keys, 0, sample, cap, options, {});
    require(input.axes[0] == 258 && input.axes[1] == -258 && input.axes[2] == 192,
            "native bindings with donor and hat");
    require(binding.action(input, options, false) == 2, "target command");
    input = binding.build(keys, 0, sample, cap, options, {});
    require(binding.action(input, options, false) == 4, "next held button delivered next tick");
    sample.buttons = {};
    binding.build(keys, 0, sample, cap, options, {});
    sample.buttons[0] = 1;
    binding.enter_modal();
    input = binding.build(keys, 0, sample, cap, options, {});
    require(!input.trigger && !input.axes[0] && !input.axes[1], "modal trigger/axis latch");
    sample.buttons[0] = 0;
    binding.build(keys, 0, sample, cap, options, {});
    sample.buttons[0] = 1;
    require(binding.build(keys, 0, sample, cap, options, {}).trigger, "trigger release did not rearm");
    hardware.resize(1);
    cap = device.capabilities();
    require(cap.buttons == 2 && !cap.throttle && !cap.rudder, "donor removal capabilities");
    require(device.poll().axes[2] == 0 && device.poll().axes[3] == 0, "removed donor still controls input");
    hardware.clear();
    require(!device.capabilities().present, "removed primary still present");
    auto saved_before = options;
    require(initialise_joystick_options(options, false).empty(), "no-device overwrite saved file");
    require(std::equal(options.begin() + 25, options.begin() + 37, saved_before.begin() + 25),
            "no-device changed Razor binding block");
    input = binding.build(keys, 0, device.poll(), {}, options, {true});
    require(input.axes == std::array<int16_t, 4>{}, "removed device contributes input");
  }
  std::cout << "GLFW host samples: merge, response, bindings, latches and removal pass\n";
  return 0;
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return 1;
}

} // namespace earthsiege2

int main() {
  return earthsiege2::run_test();
}

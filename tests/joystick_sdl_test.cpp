#include "platform/joystick.h"
#include <iostream>
#include <stdexcept>
using namespace earthsiege2;
namespace {
void require(bool value, char const *message) {
  if(!value)
    throw std::runtime_error{message};
}
} // namespace
int main() try {
  require(SDL_Init(SDL_INIT_EVENTS | SDL_INIT_JOYSTICK) == 0, SDL_GetError());
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  {
    joystick_device device;
    require(!device.capabilities().present, "test requires no physical joystick");
    int primary = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_UNKNOWN, 2, 2, 1);
    int donor = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_UNKNOWN, 2, 4, 0);
    require(primary >= 0 && donor >= 0, "virtual device creation");
    auto p = SDL_JoystickOpen(primary), d = SDL_JoystickOpen(donor);
    auto cap = device.capabilities();
    require(cap.present && cap.buttons == 6 && cap.throttle && cap.rudder && cap.hat, "merged capabilities");
    SDL_JoystickSetVirtualAxis(p, 0, 32767);
    SDL_JoystickSetVirtualAxis(p, 1, -32768);
    SDL_JoystickSetVirtualAxis(d, 0, -32768);
    SDL_JoystickSetVirtualAxis(d, 1, 32767);
    SDL_JoystickSetVirtualButton(p, 1, 1);
    SDL_JoystickSetVirtualButton(d, 0, 1);
    SDL_JoystickSetVirtualHat(p, 0, SDL_HAT_RIGHT);
    auto sample = device.poll();
    require(sample.axes == std::array<int32_t, 4>{258, -258, -258, 258}, "donor axes or response");
    require(sample.buttons == std::array<uint8_t, 8>{0, 1, 1, 0, 0, 0, 0, 0}, "merged buttons");
    require(sample.hat == std::array<uint8_t, 4>{0, 0, 0, 1}, "hat orientation");
    SDL_JoystickSetVirtualHat(p, 0, SDL_HAT_RIGHTUP);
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
    SDL_JoystickClose(d);
    require(SDL_JoystickDetachVirtual(donor) == 0, "donor removal");
    cap = device.capabilities();
    require(cap.buttons == 2 && !cap.throttle && !cap.rudder, "donor removal capabilities");
    require(device.poll().axes[2] == 0 && device.poll().axes[3] == 0, "removed donor still controls input");
    SDL_JoystickClose(p);
    require(SDL_JoystickDetachVirtual(primary) == 0, "primary removal");
    require(!device.capabilities().present, "removed primary still present");
    auto saved_before = options;
    require(initialise_joystick_options(options, false).empty(), "no-device overwrite saved file");
    require(std::equal(options.begin() + 25, options.begin() + 37, saved_before.begin() + 25),
            "no-device changed Razor binding block");
    input = binding.build(keys, 0, device.poll(), {}, options, {true});
    require(input.axes == std::array<int16_t, 4>{}, "removed device contributes input");
  }
  SDL_Quit();
  std::cout << "SDL virtual devices: merge, response, bindings, latches and removal pass\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  SDL_Quit();
  return 1;
}

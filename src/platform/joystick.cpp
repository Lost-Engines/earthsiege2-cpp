#include "joystick.h"
#include <algorithm>
#if defined(__linux__) && SDL_VERSION_ATLEAST(2, 24, 0)
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif
namespace earthsiege2 {
namespace {
auto device_axes(SDL_Joystick *device) -> std::array<int, 4> {
  std::array<int, 4> result{0, 1, 2, 3};
  int count = SDL_JoystickNumAxes(device);
  for(auto &axis : result)
    if(axis >= count)
      axis = -1;
#if defined(__linux__) && SDL_VERSION_ATLEAST(2, 24, 0)
  // evdev names flight controls; SDL numbers them in absolute-code order.
  // All controls used here precede the hat codes, whose conversion is separate.
  auto path = SDL_JoystickPath(device);
  int fd = path ? open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC) : -1;
  if(fd >= 0) {
    std::array<uint8_t, (ABS_CNT + 7) / 8> bits{};
    if(ioctl(fd, EVIOCGBIT(EV_ABS, bits.size()), bits.data()) >= 0) {
      std::array<int, ABS_HAT0X> mapping;
      mapping.fill(-1);
      int index{};
      for(int code = 0; code < ABS_HAT0X; ++code) {
        input_absinfo info{};
        if((bits[code / 8] & (1u << (code % 8))) && ioctl(fd, EVIOCGABS(code), &info) >= 0)
          mapping[code] = index++;
      }
      if(mapping[ABS_THROTTLE] >= 0 || mapping[ABS_RUDDER] >= 0 ||
         (mapping[ABS_RZ] >= 0 && mapping[ABS_Z] < 0 && mapping[ABS_RX] < 0 && mapping[ABS_RY] < 0)) {
        auto candidate = std::array{mapping[ABS_X], mapping[ABS_Y],
                                    mapping[ABS_THROTTLE] >= 0 ? mapping[ABS_THROTTLE] : mapping[ABS_Z],
                                    mapping[ABS_RUDDER] >= 0 ? mapping[ABS_RUDDER] : mapping[ABS_RZ]};
        if(candidate[0] >= 0 && candidate[1] >= 0 && index <= count)
          result = candidate;
      }
    }
    close(fd);
  }
#endif
  return result;
}
} // namespace

joystick_device::joystick_device() {
  if(!SDL_WasInit(SDL_INIT_JOYSTICK))
    owns_subsystem = SDL_InitSubSystem(SDL_INIT_JOYSTICK) == 0;
  refresh();
}
joystick_device::~joystick_device() {
  for(auto device : devices)
    if(device)
      SDL_JoystickClose(device);
  if(owns_subsystem)
    SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
}
void joystick_device::refresh() {
  int count = SDL_NumJoysticks();
  for(int i = 0; i < 2; ++i) {
    auto wanted = i < count ? SDL_JoystickGetDeviceInstanceID(i) : -1;
    if(devices[i] && (wanted != SDL_JoystickInstanceID(devices[i]) || !SDL_JoystickGetAttached(devices[i]))) {
      SDL_JoystickClose(devices[i]);
      devices[i] = nullptr;
    }
    if(!devices[i] && wanted >= 0) {
      devices[i] = SDL_JoystickOpen(i);
      if(devices[i])
        axes[i] = device_axes(devices[i]);
    }
  }
}
auto joystick_device::capabilities() -> joystick_capabilities {
  refresh();
  if(!devices[0])
    return {};

  int buttons = SDL_JoystickNumButtons(devices[0]);
  if(devices[1])
    buttons += SDL_JoystickNumButtons(devices[1]);
  return {true, std::min(buttons, 8), axes[0][2] >= 0 || devices[1], axes[0][3] >= 0 || devices[1],
          SDL_JoystickNumHats(devices[0]) > 0};
}
auto joystick_device::poll() -> joystick_sample {
  refresh();
  SDL_JoystickUpdate();
  joystick_sample result;
  if(!devices[0])
    return result;
  auto axis = [&](int device, int index) {
    if(!devices[device] || index < 0 || index >= SDL_JoystickNumAxes(devices[device]))
      return int16_t{};
    return joystick_response(uint16_t(int(SDL_JoystickGetAxis(devices[device], index)) + 32768));
  };
  result.axes[0] = axis(0, axes[0][0]);
  result.axes[1] = axis(0, axes[0][1]);
  result.axes[2] = axes[0][2] >= 0 ? axis(0, axes[0][2]) : axis(1, axes[1][0]);
  result.axes[3] = axes[0][3] >= 0 ? axis(0, axes[0][3]) : axis(1, axes[1][1]);
  int base{};
  for(auto device : devices) {
    if(!device)
      continue;
    int buttons = SDL_JoystickNumButtons(device);
    for(int i = 0; i < buttons && base + i < 8; ++i)
      result.buttons[base + i] = SDL_JoystickGetButton(device, i);
    base += buttons;
  }
  if(SDL_JoystickNumHats(devices[0]))
    switch(SDL_JoystickGetHat(devices[0], 0)) {
    case SDL_HAT_UP:
      result.hat[0] = 1;
      break;
    case SDL_HAT_DOWN:
      result.hat[1] = 1;
      break;
    case SDL_HAT_LEFT:
      result.hat[2] = 1;
      break;
    case SDL_HAT_RIGHT:
      result.hat[3] = 1;
      break;
    default:
      break; // Original POV tests accept only exact cardinal directions.
    }
  return result;
}
auto held_axis_keys(Uint8 const *keys, bool razor, bool enabled) -> std::array<bool, 14> {
  if(!enabled)
    return {};
  auto held = [&](SDL_Scancode a, SDL_Scancode b) { return bool(keys[a] || keys[b]); };
  return {held(SDL_SCANCODE_KP_7, SDL_SCANCODE_HOME),
          held(SDL_SCANCODE_KP_8, SDL_SCANCODE_UP),
          held(SDL_SCANCODE_KP_9, SDL_SCANCODE_PAGEUP),
          held(SDL_SCANCODE_KP_4, SDL_SCANCODE_LEFT),
          held(SDL_SCANCODE_KP_6, SDL_SCANCODE_RIGHT),
          held(SDL_SCANCODE_KP_1, SDL_SCANCODE_END),
          held(SDL_SCANCODE_KP_2, SDL_SCANCODE_DOWN),
          held(SDL_SCANCODE_KP_3, SDL_SCANCODE_PAGEDOWN),
          bool(keys[SDL_SCANCODE_M]),
          bool(keys[SDL_SCANCODE_J]),
          bool(keys[SDL_SCANCODE_K]),
          bool(keys[SDL_SCANCODE_I]),
          bool(razor && keys[SDL_SCANCODE_KP_MINUS]),
          bool(razor && keys[SDL_SCANCODE_KP_PLUS])};
}
} // namespace earthsiege2

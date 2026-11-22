#include "joystick.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <utility>
#include <GLFW/glfw3.h>
#if defined(__linux__)
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif // defined(__linux__)
#include "host.h"
namespace earthsiege2 {
namespace {
auto device_axes(int joystick)->std::array<int, 4> {
  std::array<int, 4> result{0, 1, 2, 3};
#if defined(__linux__)
  // Match the public GLFW identity to evdev metadata so named flight controls retain their roles.
  auto const *name{glfwGetJoystickName(joystick)};
  auto const *guid{glfwGetJoystickGUID(joystick)};
  if(!name || !guid) return result;
  std::error_code error;
  std::filesystem::directory_iterator entries{"/dev/input", error};
  for(auto end{std::filesystem::directory_iterator{}}; !error && entries != end; entries.increment(error)) {
    auto const &entry{*entries};
    if(!entry.path().filename().string().starts_with("event")) continue;
    int const fd{open(entry.path().c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC)};
    if(fd < 0) continue;
    std::array<char, 256> device_name{};
    input_id identity{};
    std::array<char, 33> device_guid{};
    bool const named{ioctl(fd, EVIOCGNAME(device_name.size()), device_name.data()) >= 0 && ioctl(fd, EVIOCGID, &identity) >= 0};
    if(named) {
      if(identity.vendor && identity.product && identity.version) {
        std::snprintf(device_guid.data(), device_guid.size(), "%02x%02x0000%02x%02x0000%02x%02x0000%02x%02x0000",
                      identity.bustype & 255, identity.bustype >> 8, identity.vendor & 255, identity.vendor >> 8,
                      identity.product & 255, identity.product >> 8, identity.version & 255, identity.version >> 8);
      } else {
        std::snprintf(device_guid.data(), device_guid.size(), "%02x%02x0000", identity.bustype & 255, identity.bustype >> 8);
        for(size_t i{0}; i < 11; ++i) std::snprintf(device_guid.data() + 8 + i * 2, 3, "%02x", static_cast<unsigned char>(device_name[i]));
        device_guid[30] = device_guid[31] = '0';
      }
    }
    bool const matches{named && std::string_view{device_name.data()} == name && std::string_view{device_guid.data()} == guid};
    if(matches) {
      std::array<uint8_t, (ABS_CNT + 7) / 8> bits{};
      if(ioctl(fd, EVIOCGBIT(EV_ABS, bits.size()), bits.data()) >= 0) {
        std::array<int, ABS_HAT0X> mapping;
        mapping.fill(-1);
        int index{0};
        for(int code{0}; code < ABS_HAT0X; ++code) {
          input_absinfo info{};
          if((bits[code / 8] & (1u << (code % 8))) && ioctl(fd, EVIOCGABS(code), &info) >= 0) mapping[code] = index++;
        }
        if(mapping[ABS_THROTTLE] >= 0 || mapping[ABS_RUDDER] >= 0 ||
           (mapping[ABS_RZ] >= 0 && mapping[ABS_Z] < 0 && mapping[ABS_RX] < 0 && mapping[ABS_RY] < 0)) {
          auto const candidate{std::array{mapping[ABS_X], mapping[ABS_Y],
              mapping[ABS_THROTTLE] >= 0 ? mapping[ABS_THROTTLE] : mapping[ABS_Z],
              mapping[ABS_RUDDER] >= 0 ? mapping[ABS_RUDDER] : mapping[ABS_RZ]}};
          if(candidate[0] >= 0 && candidate[1] >= 0) result = candidate;
        }
      }
    }
    close(fd);
    if(matches) break;
  }
#else
  static_cast<void>(joystick);
#endif // defined(__linux__)
  return result;
}
auto read_devices()->std::vector<host_joystick> {
  std::vector<host_joystick> result;
  if(headless_mode() || environment_enabled("EARTHSIEGE2_IGNORE_JOYSTICKS")) return result;
  static std::array<std::string, GLFW_JOYSTICK_LAST + 1> identities{};
  static std::array<std::array<int, 4>, GLFW_JOYSTICK_LAST + 1> mapping{};
  for(int id{GLFW_JOYSTICK_1}; id <= GLFW_JOYSTICK_LAST; ++id) {
    if(!glfwJoystickPresent(id)) {
      identities[id].clear();
      continue;
    }
    auto const *name{glfwGetJoystickName(id)};
    auto const *guid{glfwGetJoystickGUID(id)};
    std::string const identity{std::string{guid ? guid : ""} + ":" + (name ? name : "")};
    if(identities[id] != identity) {
      mapping[id] = device_axes(id);
      identities[id] = identity;
    }
    host_joystick sample{
      .id = id,
      .axis_map = mapping[id]
    };
    int count{0};
    if(auto const *data{glfwGetJoystickAxes(id, &count)}) sample.axes.assign(data, data + count);
    if(auto const *data{glfwGetJoystickButtons(id, &count)}) sample.buttons.assign(data, data + count);
    if(auto const *data{glfwGetJoystickHats(id, &count)}) sample.hats.assign(data, data + count);
    result.push_back(std::move(sample));
    if(result.size() == 2) break;
  }
  return result;
}
} // anonymous namespace
joystick_device::joystick_device(joystick_source input) : source{input ? std::move(input) : read_devices} {
  refresh();
}
void joystick_device::refresh() {
  devices = source();
  if(devices.size() > 2) devices.resize(2);
}
bool joystick_device::has_axis(size_t device, size_t role) const {
  return device < devices.size() && devices[device].axis_map[role] >= 0 &&
      static_cast<size_t>(devices[device].axis_map[role]) < devices[device].axes.size();
}
auto joystick_device::capabilities()->joystick_capabilities {
  refresh();
  if(devices.empty()) return {};
  size_t buttons{0};
  for(auto const &device : devices) buttons += device.buttons.size();
  return {true, static_cast<int>(std::min(buttons, size_t{8})), has_axis(0, 2) || has_axis(1, 0),
          has_axis(0, 3) || has_axis(1, 1), !devices[0].hats.empty()};
}
auto joystick_device::poll()->joystick_sample {
  refresh();
  joystick_sample result;
  if(devices.empty()) return result;
  auto axis{[&](size_t device, size_t role){
    if(!has_axis(device, role)) return int16_t{};
    auto const value{devices[device].axes[devices[device].axis_map[role]]};
    if(!std::isfinite(value)) return int16_t{};
    auto const normal{std::clamp(value, -1.0f, 1.0f)};
    auto const sample{32768 + std::lround(normal * (normal < 0 ? 32768 : 32767))};
    return joystick_response(static_cast<uint16_t>(sample));
  }};
  result.axes[0] = axis(0, 0);
  result.axes[1] = axis(0, 1);
  result.axes[2] = has_axis(0, 2) ? axis(0, 2) : axis(1, 0);
  result.axes[3] = has_axis(0, 3) ? axis(0, 3) : axis(1, 1);
  size_t base{0};
  for(auto const &device : devices) {
    for(size_t i{0}; i < device.buttons.size() && base + i < 8; ++i) result.buttons[base + i] = device.buttons[i] != 0;
    base += device.buttons.size();
  }
  if(!devices[0].hats.empty()) {
    switch(devices[0].hats[0]) {
    case GLFW_HAT_UP:
      result.hat[0] = 1;
      break;
    case GLFW_HAT_DOWN:
      result.hat[1] = 1;
      break;
    case GLFW_HAT_LEFT:
      result.hat[2] = 1;
      break;
    case GLFW_HAT_RIGHT:
      result.hat[3] = 1;
      break;
    default:
      break;                                                                   // Original POV tests accept only exact cardinal directions.
    }
  }
  return result;
}
auto held_axis_keys(uint8_t const *keys, bool razor, bool enabled)->std::array<bool, 14> {
  if(!enabled) return {};
  auto held{[&](int a, int b){return bool(keys[a] || keys[b]);}};
  return {held(GLFW_KEY_KP_7, GLFW_KEY_HOME), held(GLFW_KEY_KP_8, GLFW_KEY_UP), held(GLFW_KEY_KP_9, GLFW_KEY_PAGE_UP),
          held(GLFW_KEY_KP_4, GLFW_KEY_LEFT), held(GLFW_KEY_KP_6, GLFW_KEY_RIGHT), held(GLFW_KEY_KP_1, GLFW_KEY_END),
          held(GLFW_KEY_KP_2, GLFW_KEY_DOWN), held(GLFW_KEY_KP_3, GLFW_KEY_PAGE_DOWN),
          bool(keys[GLFW_KEY_M]), bool(keys[GLFW_KEY_J]), bool(keys[GLFW_KEY_K]), bool(keys[GLFW_KEY_I]),
          bool(razor && keys[GLFW_KEY_KP_SUBTRACT]), bool(razor && keys[GLFW_KEY_KP_ADD])};
}
} // namespace earthsiege2

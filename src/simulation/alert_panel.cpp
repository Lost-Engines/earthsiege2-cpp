#include "alert_panel.h"
#include <algorithm>
#include <stdexcept>
namespace earthsiege2 {
alert_panel_state::alert_panel_state(int value, uint32_t now) : status{value}, refresh_after{now} {
  if(value < -1 || value >= 20) {
    throw std::runtime_error{"unknown alert panel status"};
  }
  count = value <= 0 || value == 2 || value == 3 || value == 7 || value == 8 || value == 17 || value == 18
              ? 1
              : 2;
}
void alert_panel_state::click(int row, uint32_t now) {
  if(row >= 0 && row < count && states[row] != 2) {
    close = status < 0 ? 1 : 2 + row;
    refresh_after = now;
  }
}
void alert_panel_state::press(int row, uint32_t now) {
  if(row < 0 || row >= count || states[row] == 2) {
    return;
  }
  click(row, now);
  flashes[row] = now + 10;
}
auto alert_panel_state::event(uint16_t command, bool trigger, bool second, uint32_t now)->int {
  auto next{[&]{focus = (focus + 1) % count;}};
  if(trigger) {
    if(focus < 0) {
      focus = 0;
    } else {
      press(focus, now);
    }
    return 0;
  }
  if(second) {
    next();
    return 1;
  }
  switch(command & 0x47ff) {
  case 1:
    press(0, now);
    break;
  case 28:
    if(focus < 0) {
      focus = 0;
    } else {
      press(focus, now);
    }
    break;
  case 15:
  case 0x52:
    next();
    break;
  default:
    break;
  }
  return -1;
}
auto alert_panel_state::present(uint32_t now)->bool {
  bool flashing{false};
  for(int i{0}; i < count; ++i) {
    if(!flashes[i]) {
      continue;
    }
    if(now >= flashes[i]) {
      flashes[i] = 0;
      states[i] = 0;
    } else {
      states[i] = 1;
      flashing = true;
    }
  }
  if(close && flashing) {
    pending = close;
    close = 0;
  } else if(pending) {
    close = pending;
    pending = 0;
  }
  // Win95 1.1 0x454b51. Entry and button clicks reset the deadline.
  // A tape can finish a whole dialog before the next 16 ms tick.
  if(now <= refresh_after) {
    return false;
  }
  refresh_after = now + 1;
  return true;
}
} // namespace earthsiege2

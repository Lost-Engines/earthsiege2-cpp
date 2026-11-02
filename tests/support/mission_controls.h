#pragma once
#include "simulation/mission_runtime.h"
#include "simulation/alert_panel.h"
#include <algorithm>
namespace earthsiege2::fixture {
// Match the original probe's Tab/Enter choice to leave an ending dialog.
inline auto accept_mission_ending(int status) -> int {
  constexpr std::array<int, 20> buttons{1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1};
  // A one-button warning cannot select the non-existent second button.
  return std::min(buttons.at(size_t(status)), alert_panel_state{status}.count - 1);
}
// Device command subset used by process captures. These call the same live
// operations as mission_window's key bindings, during the primary input pass.
inline void mission_command(mission_runtime &world, int code, pilot_controls &input) {
  auto player = world.player();
  auto &h = *world.combat().herc(player);
  switch(code) {
  case 0:
    break;
  case 0x28:
    world.choose_player_target(true);
    break;
  case 0x11:
    h.select_next();
    break;
  case 0x13:
    // Death opens the outside view and disables the cockpit widget handler.
    // R belongs to that handler; W and nearest-target remain global commands.
    if(!h.health.destroyed) {
      h.health.radar = !h.health.radar;
      world.combat().refresh();
    }
    break;
  case 0x14:
    if(world.aircraft().flies(player))
      break;
    h.auto_track = !h.auto_track;
    if(!h.auto_track)
      input.centre = true;
    break;
  default:
    throw std::runtime_error{"unsupported original-process input command " + std::to_string(code)};
  }
}
} // namespace earthsiege2::fixture

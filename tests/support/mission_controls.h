#pragma once
#include <algorithm>
#include "simulation/alert_panel.h"
#include "simulation/mission_runtime.h"
namespace earthsiege2::fixture {
// Match the original probe's Tab/Enter choice to leave an ending dialog.
inline std::array<int, 20> constexpr ending_buttons{1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1};
inline auto accept_mission_ending(int status)->int {
  // A one-button warning cannot select the non-existent second button.
  return std::min(ending_buttons.at(size_t(status)), alert_panel_state{status}.count - 1);
}
// Headless captures have no mission_window to switch to the automatic outside
// view. Apply its widget gate at the same post-tick, pre-draw boundary.
inline void prepare_mission_frame(mission_runtime &world) {
  if(world.combat().unit(world.player()).destroyed && !world.timing.frozen) {
    world.cockpit_visible = false;
  }
  world.prepare_draw();
}
// Device command subset used by process captures. These call the same live
// operations as mission_window's key bindings, during the primary input pass.
inline auto mission_command(mission_runtime &world, int code, pilot_controls &input)->bool {
  auto player = world.player();
  auto &h{*world.combat().herc(player)};
  switch(code) {
  case 0:
    break;
  case 0x10:
    {
    // Q asks for the mission report; the probe selects its ordinary exit button.
    // Sim_PollPlayerInput still completes this tick's control update.
    auto status = world.rules().query();
    world.final_status = status;
    auto answer = world.show_alert ? world.show_alert(status) : -1;
    return answer == ending_buttons.at(size_t(status));
  }
  case 0x1c:
    world.choose_player_target(false);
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
    if(world.aircraft().flies(player)) {
      break;
    }
    h.auto_track = !h.auto_track;
    if(!h.auto_track) {
      input.centre = true;
    }
    break;
  default:
    throw std::runtime_error{"unsupported original-process input command " + std::to_string(code)};
  }
  return false;
}
} // namespace earthsiege2::fixture

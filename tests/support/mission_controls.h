#pragma once
#include "simulation/mission_runtime.h"
namespace earthsiege2::fixture {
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
  case 0x13:
    h.health.radar = !h.health.radar;
    world.combat().refresh();
    break;
  case 0x14:
    h.auto_track = !h.auto_track;
    if(!h.auto_track)
      input.centre = true;
    break;
  default:
    throw std::runtime_error{"unsupported original-process input command " + std::to_string(code)};
  }
}
} // namespace earthsiege2::fixture

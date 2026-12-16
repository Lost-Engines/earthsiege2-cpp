#pragma once
#include <functional>
#include "resources/mission.h"
#include "resources/squad.h"
#include "simulation/device_input.h"
#include "simulation/preferences.h"
namespace earthsiege2 {
struct demo_start {
  mission_script script;
  squad_data squad;
  std::array<int16_t, 1000> flags{};
  game_options options;
};
auto prepare_demo(replay_tape const &tape, game_options const &live)->demo_start;
struct recorded_mouse {
  std::array<int32_t, 2> position;
  uint16_t down{0};
  uint16_t up{0};
  uint16_t held{0};
  bool twice{false};
};
// One cursor is shared by the mission and its nested modal panels. A panel's
// reads do not advance the simulation clock. Keyboard and pointer queues drain
// inside the input builder, before the main command is dispatched by the pilot.
class demo_playback {
  replay_player player;
  uint16_t buttons{0};
  std::array<int32_t, 2> release{};
  bool cancelled{false};

public:
  bool paced{false};
  std::function<void(uint16_t)> command;
  std::function<void(recorded_mouse const &)> mouse;
  explicit demo_playback(replay_tape const &tape) : player{tape} {}
  auto poll(bool backturn, input_latch latch)->device_input;
  void cancel() {
    cancelled = true;
  }
  auto stopped() const->bool {
    return cancelled || !player.running();
  }
  auto position() const->size_t {
    return player.position();
  }
};
// Modal panels replace the mouse receiver while preserving the tape cursor.
class demo_mouse_scope {
  demo_playback *playback;
  std::function<void(recorded_mouse const &)> saved;

public:
  demo_mouse_scope(demo_playback *p, std::function<void(recorded_mouse const &)> receiver);
  ~demo_mouse_scope();
  demo_mouse_scope(demo_mouse_scope const &) = delete;
  auto operator=(demo_mouse_scope const &)->demo_mouse_scope & = delete;
};
} // namespace earthsiege2

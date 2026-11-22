#pragma once
#include "resources/replay.h"
namespace earthsiege2 {
struct device_input {
  int16_t command{0};
  std::array<int32_t, 2> pointer{};
  bool left{false};
  bool right{false};
  bool trigger{false};
  std::array<int16_t, 4> axes{};
  std::array<uint8_t, 8> buttons{};
  std::array<uint8_t, 4> hat{};
  int16_t delta{0};
  auto snapshot() const->std::vector<uint8_t>;
};
// Key order: keypad 7,8,9,4,6,1,2,3, then M,J,K,I,keypad minus,plus.
auto keyboard_axes(std::span<bool const, 14> held)->std::array<int16_t, 4>;
struct input_latch {
  bool enabled{false};
  bool held{false};
};
auto tape_input(replay_frame const &frame, bool backturn = false, input_latch latch = {})->device_input;
class replay_player {
  replay_tape const &tape;
  size_t cursor{0};
  bool active{true};
  bool aborted{false};

public:
  replay_player(replay_tape const &source) : tape{source} {}
  auto next(int16_t live_command = 0, bool demo = false)->replay_frame const *;
  auto running() const->bool {
    return active;
  }
  auto abort_requested() const->bool {
    return aborted;
  }
  auto position() const->size_t {
    return cursor;
  }
};
} // namespace earthsiege2

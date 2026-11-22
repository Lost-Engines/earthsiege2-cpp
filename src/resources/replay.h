#pragma once
#include <array>
#include "resources/binary_reader.h"
#include "resources/binary_writer.h"
namespace earthsiege2 {
struct replay_mouse {
  int32_t x{}, y{};
  uint16_t buttons{};
  int32_t timestamp{};
  auto operator==(replay_mouse const &) const->bool = default;
};
struct replay_frame {
  int16_t command{};
  std::array<int16_t, 4> axes{};
  int16_t delta{};
  uint8_t buttons{}, hat{}, raw_buttons{}, trigger{}, reserved{};
  std::vector<replay_mouse> mouse;
  std::vector<int16_t> commands;
};
struct replay_tape {
  std::array<std::vector<uint8_t>, 7>
      files;                                                                   // script, squad, flags, preferences, restore, object strings, controls
  std::array<uint8_t, 8> capabilities{};
  std::vector<replay_frame> frames;
};
auto read_replay_frame(binary_reader &file)->replay_frame;
void write_replay_frame(binary_writer &file, replay_frame const &frame);
auto read_replay(bytes data)->replay_tape;
auto write_replay(replay_tape const &tape)->std::vector<uint8_t>;
} // namespace earthsiege2

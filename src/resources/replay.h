#pragma once
#include <array>
#include "resources/binary_reader.h"
#include "resources/binary_writer.h"
namespace earthsiege2 {
struct replay_mouse {
  int32_t x{0};
  int32_t y{0};
  uint16_t buttons{0};
  int32_t timestamp{0};
  auto operator==(replay_mouse const &) const->bool = default;
};
struct replay_frame {
  int16_t command{0};
  std::array<int16_t, 4> axes{};
  int16_t delta{0};
  uint8_t buttons{0};
  uint8_t hat{0};
  uint8_t raw_buttons{0};
  uint8_t trigger{0};
  uint8_t reserved{0};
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

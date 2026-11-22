#include "replay.h"
#include <algorithm>
namespace earthsiege2 {
auto read_replay_frame(binary_reader &file)->replay_frame {
  replay_frame f;
  f.command = file.integer<int16_t>();
  for(auto &axis : f.axes) {
    axis = file.integer<int16_t>();
  }
  f.delta = file.integer<int16_t>();
  auto packed = file.integer<uint8_t>();
  f.buttons = packed & 15;
  f.hat = packed >> 4;
  f.raw_buttons = file.integer<uint8_t>();
  f.trigger = file.integer<uint8_t>();
  f.reserved = file.integer<uint8_t>();
  auto mouse = file.integer<uint32_t>();
  auto commands = file.integer<uint32_t>();
  if(uint64_t(mouse) * 14 + uint64_t(commands) * 2 > file.remaining()) {
    file.fail("truncated replay event records");
  }
  for(uint32_t i{0}; i < mouse; ++i) {
    f.mouse.push_back({file.integer<int32_t>(), file.integer<int32_t>(), file.integer<uint16_t>(),
                       file.integer<int32_t>()});
  }
  for(uint32_t i{0}; i < commands; ++i) {
    f.commands.push_back(file.integer<int16_t>());
  }
  return f;
}
void write_replay_frame(binary_writer &file, replay_frame const &f) {
  file.integer(f.command);
  for(auto axis : f.axes) {
    file.integer(axis);
  }
  file.integer(f.delta);
  file.integer<uint8_t>(f.buttons | (f.hat << 4));
  file.integer(f.raw_buttons);
  file.integer(f.trigger);
  file.integer(f.reserved);
  file.integer<uint32_t>(f.mouse.size());
  file.integer<uint32_t>(f.commands.size());
  for(auto const &m : f.mouse) {
    file.integer(m.x);
    file.integer(m.y);
    file.integer(m.buttons);
    file.integer(m.timestamp);
  }
  for(auto command : f.commands) {
    file.integer(command);
  }
}
auto read_replay(bytes data)->replay_tape {
  binary_reader file{data, "input tape"};
  replay_tape tape;
  for(auto &part : tape.files) {
    auto raw = file.take(file.integer<uint32_t>());
    part.assign(raw.begin(), raw.end());
  }
  auto caps = file.take(8);
  std::copy(caps.begin(), caps.end(), tape.capabilities.begin());
  while(file.remaining()) {
    tape.frames.push_back(read_replay_frame(file));
  }
  return tape;
}
auto write_replay(replay_tape const &tape)->std::vector<uint8_t> {
  binary_writer file;
  for(auto const &part : tape.files) {
    file.integer<uint32_t>(part.size());
    file.append(part);
  }
  file.append(tape.capabilities);
  for(auto const &frame : tape.frames) {
    write_replay_frame(file, frame);
  }
  return file.take();
}
} // namespace earthsiege2

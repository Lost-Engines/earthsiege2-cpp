#include "device_input.h"
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto keyboard_axes(std::span<bool const, 14> held)->std::array<int16_t, 4> {
  std::array<std::array<int, 2>, 14> constexpr steps{{{-1, -1},
                                                      {0, -1},
                                                      {1, -1},
                                                      {-1, 0},
                                                      {1, 0},
                                                      {-1, 1},
                                                      {0, 1},
                                                      {1, 1},
                                                      {0, -1},
                                                      {-1, 0},
                                                      {1, 0},
                                                      {0, 1},
                                                      {0, -1},
                                                      {0, 1}}};
  std::array<int16_t, 4> out{};
  for(size_t i = 0; i < 8; ++i) {
    if(held[i]) {
      bool diagonal = steps[i][0] && steps[i][1];
      if(diagonal) {
        out[0] = out[1] = 0;
      }
      out[0] += steps[i][0] * 128;
      out[1] += steps[i][1] * 128;
      if(diagonal) {
        break;
      }
    }
  }
  for(size_t i = 8; i < 14; ++i) {
    if(held[i]) {
      out[2] = steps[i][0] * 128;
      out[3] = steps[i][1] * 128;
      break;
    }
  }
  return out;
}
auto device_input::snapshot() const->std::vector<uint8_t> {
  binary_writer w;
  w.integer(command);
  for(auto value : pointer) {
    w.integer(value);
  }
  w.integer<uint8_t>(left);
  w.integer<uint8_t>(right);
  w.integer<uint8_t>(0);
  w.integer<uint8_t>(trigger);
  for(auto value : axes) {
    w.integer(value);
  }
  w.append(buttons);
  w.append(hat);
  w.integer<uint64_t>(0);                                                      // Native axis pointers are normalized in the independent captures.
  w.integer<uint32_t>(0);
  w.integer(delta);
  return w.take();
}
auto tape_input(replay_frame const &f, bool backturn, input_latch latch)->device_input {
  device_input input;
  input.command = f.command;
  input.axes = f.axes;
  input.delta = f.delta;
  input.trigger = f.trigger & 1;
  if(latch.enabled && latch.held) {
    input.axes[0] = input.axes[1] = 0;
  }
  if(backturn && input.axes[1] > 0) {
    input.axes[0] = wrap_word(-int(input.axes[0]));
  }
  for(size_t i = 0; i < 4; ++i) {
    input.buttons[i] = (f.buttons >> i) & 1;
    input.hat[i] = (f.hat >> i) & 1;
  }
  return input;
}
auto replay_player::next(int16_t command, bool demo)->replay_frame const * {
  if(!active) {
    return nullptr;
  }
  if(demo && command) {
    aborted = true;
  }
  if(command == 0x412 || cursor == tape.frames.size()) {
    active = false;
    aborted = aborted || demo;
    return nullptr;
  }
  return &tape.frames[cursor++];
}
} // namespace earthsiege2

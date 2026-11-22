#include "demo_playback.h"
#include <algorithm>
#include <utility>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto prepare_demo(replay_tape const &t, game_options const &live)->demo_start {
  demo_start start{read_mission_script(t.files[0]), read_squad(t.files[1]), {}, {}};
  binary_reader flags{t.files[2], "recorded mission flags"};
  for(auto &f : start.flags) {
    f = flags.integer<int16_t>();
  }
  flags.require_end();
  if(t.files[3].size() != start.options.size()) {
    throw std::runtime_error{"recorded preferences must contain 54 bytes"};
  }
  std::copy(t.files[3].begin(), t.files[3].end(), start.options.begin());
  for(auto i : {0, 1, 2, 3, 8, 9, 10}) {
    start.options[i] = live[i];
  }
  return start;
}
auto demo_playback::poll(bool backturn, input_latch latch)->device_input {
  if(stopped()) {
    return {};
  }
  auto frame = player.next(0, true);
  if(!frame) {
    return {};
  }
  auto input = tape_input(*frame, backturn, latch);
  input.command &= 0x47ff;
  for(auto code : frame->commands) {
    if(command) {
      command(uint16_t(code) & 0x47ff);
  }
    }
  for(auto const &m : frame->mouse) {
    recorded_mouse event{
        {m.x, m.y}, uint16_t(m.buttons & ~buttons), uint16_t(buttons & ~m.buttons), m.buttons};
    for(int i = 0; i < 2; ++i) {
      if(event.up & (1 << i)) {
        if(wrap_long(int64_t(m.timestamp) - release[i]) < 30) {
          event.twice = true;
        }
        release[i] = m.timestamp;
      }
    }
    buttons = m.buttons;
    if(mouse) {
      mouse(event);
    }
  }
  return input;
}
demo_mouse_scope::demo_mouse_scope(demo_playback *p, std::function<void(recorded_mouse const &)> receiver)
    : playback{p} {
  if(p) {
    saved = std::exchange(p->mouse, std::move(receiver));
  }
}
demo_mouse_scope::~demo_mouse_scope() {
  if(playback) {
    playback->mouse = std::move(saved);
  }
}
} // namespace earthsiege2

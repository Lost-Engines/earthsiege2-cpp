#pragma once
#include "simulation/random_state.h"
namespace earthsiege2 {
// Timers are original unsigned coarse ticks (16 ms). Hit shake moves the whole
// displayed canvas; a footstep changes only the world projection behind it.
class cockpit_motion {
public:
  uint32_t hit_end{}, next_toggle{}, step_start{}, step_end{};
  int kick{}, projection_kick{}, band_y{}, low{}, high{}, window_y{}, widget_y{};
  int16_t total{};
  bool armed{}, impact{}, saved_palette{}, original_palette{}, palette_flag{};
  int mode{}, shift{1};
  bool transitioning{}, rearm_after_slide{};
  void hit(uint32_t now, random_state &random);
  void hit_tick(uint32_t now, random_state &random);
  void step(uint32_t now);
  void step_tick(uint32_t now);
  void set_band(uint16_t amplitude);
  void shake(uint16_t amount);
  void clear_shake();
  void clear_kick();
  void change_view(int next);
  void finish_slide();
};
} // namespace earthsiege2

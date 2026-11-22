#pragma once
#include "simulation/random_state.h"
namespace earthsiege2 {
// Timers are original unsigned coarse ticks (16 ms). Hit shake moves the whole
// displayed canvas; a footstep changes only the world projection behind it.
class cockpit_motion {
public:
  uint32_t hit_end{0};
  uint32_t next_toggle{0};
  uint32_t step_start{0};
  uint32_t step_end{0};
  int kick{0};
  int projection_kick{0};
  int band_y{0};
  int low{0};
  int high{0};
  int window_y{0};
  int widget_y{0};
  int16_t total{0};
  bool armed{false};
  bool impact{false};
  bool saved_palette{false};
  bool original_palette{false};
  bool palette_flag{false};
  int mode{0};
  int shift{1};
  bool transitioning{false};
  bool rearm_after_slide{false};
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

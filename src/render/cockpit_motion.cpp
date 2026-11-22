#include "cockpit_motion.h"
#include <algorithm>
#include <array>
#include <utility>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
void cockpit_motion::set_band(uint16_t amplitude) {
  if(mode == 4 || transitioning) {
    return;
  }
  band_y = 0;
  low = mode == 1 ? -int(amplitude) : 0;
  high = mode == 1 ? 0 : int(amplitude);
  total = 0;
  armed = true;
}
void cockpit_motion::shake(uint16_t amount) {
  if(!armed || mode == 4) {
    return;
  }
  auto below = wrap_word(int64_t(band_y) - low);
  auto above = wrap_word(int64_t(high) - band_y);
  int delta = below < above ? std::min<int>(above, amount) : -std::min<int>(below, amount);
  band_y = wrap_long(int64_t(band_y) + delta);
  window_y = band_y;
  total = wrap_word(int64_t(total) + delta);
  widget_y -= delta;
}
void cockpit_motion::clear_shake() {
  if(!armed || mode == 4) {
    return;
  }
  window_y = 0;
  widget_y += total;
  total = 0;
  armed = false;
}
void cockpit_motion::clear_kick() {
  projection_kick -= kick;
  kick = 0;
}
void cockpit_motion::change_view(int next) {
  if(next == mode) {
    return;
  }
  if(armed) {
    clear_shake();
    rearm_after_slide = true;
  }
  if(next == 4) {
    rearm_after_slide = false;
  }
  mode = next;
  // ApplyViewState copies the new VUE projection pair. It does not reset the
  // separate KickOffset global, so its next update still subtracts the old kick.
  projection_kick = 0;
  window_y = widget_y = 0;
}
void cockpit_motion::finish_slide() {
  transitioning = false;
  if(rearm_after_slide) {
    set_band(10);
  }
}
void cockpit_motion::hit(uint32_t now, random_state &random) {
  if(mode == 4) {
    return;
  }
  if(hit_end) {
    impact = original_palette;
    palette_flag = false;
    clear_shake();
  }
  hit_end = now + 60;
  if(!next_toggle) {
    next_toggle = now + uint16_t(random.next()) % 10;
    saved_palette = original_palette = impact;
    impact = palette_flag = true;
    set_band(uint16_t(5u << shift));
  }
}
void cockpit_motion::hit_tick(uint32_t now, random_state &random) {
  if(mode == 4) {
    hit_end = 0;
  }
  if(hit_end) {
    if(now < hit_end) {
      if(now > next_toggle) {
        std::swap(impact, saved_palette);
        palette_flag = !palette_flag;
        next_toggle = now + uint16_t(random.next()) % 10;
      }
      shake(uint16_t(random.next()) % 5);
    } else {
      hit_end = 0;                                                             // The restoration runs on the following frame.
    }
  } else if(next_toggle) {
    impact = original_palette;
    palette_flag = false;
    next_toggle = 0;
    clear_shake();
  }
}
void cockpit_motion::step(uint32_t now) {
  if(mode == 4) {
    return;
  }
  clear_kick();
  step_start = now;
  step_end = now + 60;
}
void cockpit_motion::step_tick(uint32_t now) {
  if(mode == 4 || now > step_end) {
    step_end = 0;
  }
  if(!step_end) {
    return;
  }
  if(now < step_end) {
    std::array constexpr curve{1, 2, 3, 4, 5, 5, 4, 3, 2, 1};
    unsigned index = (now - step_start) * 10u / 60u;
    int value = curve.at(index);
    int next = shift ? value << (shift - 1) : value >> 1;
    projection_kick += next - kick;
    kick = next;
  } else {
    clear_kick();
    step_end = 0;
  }
}
} // namespace earthsiege2

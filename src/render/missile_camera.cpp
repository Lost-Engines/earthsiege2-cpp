#include "missile_camera.h"
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto mfd_mode::select(int value)->bool {
  if(value < 0 || value > 5 || value == selected) {
    return false;
  }
  selected = value;
  if(holding != -1) {
    armed = false;
    holding = -1;
  }
  return true;
}
auto mfd_mode::synchronize(bool eo)->bool {
  if(holding == -1 && eo) {
    if(armed) {
      saved = int16_t(selected);
      bool changed = select(5);
      holding = 5;
      return changed;
    }
    holding = 5;
    armed = true;
  } else if(holding != -1 && !eo) {
    bool changed = select(saved);
    armed = true;
    return changed;
  }
  return false;
}
auto missile_camera_state::update(bool tracked, bool enabled, bool locked)->int {
  if(tracked || enabled || locked) {
    dirty = 2;
  }
  if(dirty == 2) {
    --dirty;
    return 1;
  }
  if(dirty == 1) {
    --dirty;
    return 2;
  }
  return 0;
}
auto missile_camera_state::paint(missile_camera_input &in)->missile_camera_picture {
  missile_camera_picture out;
  if(in.strike) {
    if(in.strike != previous_strike) {
      deadline = in.now + 30;
      flash_phase = true;
      previous_strike = in.strike;
    }
    if(in.now < deadline) {
      flash_phase = !flash_phase;
      out.background = flash_phase ? 16 : 19;
      return out;
    }
    previous_strike = in.strike = false;
  }
  if(in.tracked && in.live) {
    out.kind = missile_picture::world;
    out.background = 16;
    out.position = in.position;
    out.angles = in.angles;
    out.position[0] =
        wrap_long(int64_t(out.position[0]) + wrap_word(fixed_multiply(500, model_cosine(in.angles[2]), 14)));
    out.position[1] =
        wrap_long(int64_t(out.position[1]) +
                  wrap_word(fixed_multiply(500, model_cosine(wrap_word(int(in.angles[2]) - 0x4000)), 14)));
    return out;
  }
  in.tracked = false;
  out.kind = in.ammunition ? missile_picture::ready : missile_picture::empty;
  out.background = 17;
  out.lock_font = in.locked ? 3 : 2;
  out.lock_background = in.locked ? (in.now & 32 ? 9 : 19) : 4;
  return out;
}
} // namespace earthsiege2

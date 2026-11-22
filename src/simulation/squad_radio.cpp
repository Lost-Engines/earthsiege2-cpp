#include "squad_radio.h"
namespace earthsiege2 {
void service_radio(squad_radio &s, uint32_t now, radio_hooks &h) {
  h.service_speech();
  for(int slot{0}; slot < 3; ++slot) {
    auto &b{s.boxes[slot]};
    if(!b.occupied) {
      continue;
    }
    if(s.speaker == slot && (b.comms_out || b.phase == 0)) {
      s.speaker = -1;
    }
    auto idle{[&]{
      if(b.previous != 0 || s.repaint) {
        h.idle(slot);
        s.repaint = !h.flush(slot);
      }
    }};
    switch(b.phase) {
    case 3:
      if(now < b.deadline) {
        h.static_frame(slot);
        break;
      }
      b.phase = 0;
      idle();
      break;
    case 0:
      idle();
      break;
    case 1:
      if(now < b.deadline || b.comms_out) {
        h.static_frame(slot);
        break;
      }
      b.phase = 2;
      [[fallthrough]];
    case 2:
      {
      int frame;
      if(b.previous != b.phase) {
        h.ready(b.token);
        frame = h.start_speech(slot) ? h.speech_frame(slot) : -1;
        if(b.message == 37) {
          b.deadline = now + 5;
        }
      } else {
        frame = h.speech_frame(slot);
      }
      if(frame != -1) {
        if(b.message == 37) {
          h.scream(slot);
        } else {
          h.portrait(slot, frame);
        }
        break;
      }
      h.cancel(b.token);
      if(b.message == 37) {
        b.comms_out = true;
        b.phase = 1;
      } else {
        b.phase = 3;
        b.deadline = now + 20;
        if(!h.static_playing()) {
          h.hiss();
        }
        if(b.destroyed) {
          b.comms_out = true;
        }
      }
      h.static_frame(slot);
      break;
    }
    default:
      break;
    }
    b.previous = b.phase;
  }
}
} // namespace earthsiege2

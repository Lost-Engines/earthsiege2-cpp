#include "locomotion.h"
#include "simulation/fixed_math.h"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>
namespace earthsiege2 {
auto normalise_chassis(chassis_profile const &stored) -> chassis_profile {
  auto result = stored;
  auto put = [&](size_t offset, int64_t value) {
    uint16_t word = uint16_t(value);
    result.raw[offset] = uint8_t(word);
    result.raw[offset + 1] = uint8_t(word >> 8);
  };
  if(!stored.field(78)) {
    if(!stored.field(194))
      throw std::runtime_error{"zero chassis stride divisor"};
    int64_t scale = (int64_t(stored.field(196)) * 400 * 65536) / stored.field(194);
    for(size_t at : {2, 4, 44, 108})
      put(at, int64_t(stored.field(at)) * scale >> 16);
    put(192, int(stored.field(4)) * 315 >> 10);
  }
  put(198, stored.field(4));
  return result;
}
auto apply_throttle(int16_t throttle, int16_t steer, int16_t axis, chassis_profile const &p, bool incremental,
                    int16_t direction) -> throttle_result {
  bool dirty{};
  if(!incremental && direction) {
    int amount = std::abs(int(axis) - 256) * 2;
    throttle = wrap_word(amount < 100 ? 0 : amount * (direction < 0 ? -1 : 1));
    axis = 0;
    dirty = true;
  }
  if(direction < 0)
    axis = wrap_word(-int(axis));
  int absolute = std::min(std::abs(int(axis)), 32767);
  if((absolute > 60 && axis <= 0) || (absolute <= 60 && throttle >= 0))
    steer = wrap_word(-int(steer));
  int16_t step = wrap_word(145 * -int(axis) >> 8);
  if(step) {
    dirty = true;
    int16_t value = wrap_word(int(throttle) + step);
    if(throttle && ((value < 0) != (throttle < 0)))
      throttle = 0;
    else
      throttle = int16_t(std::clamp<int>(value, direction > 0 ? 0 : -1024, direction < 0 ? 0 : 1024));
  }
  int16_t maximum = throttle < 0 ? wrap_word(-int(p.field(2))) : p.field(4);
  return {throttle, steer, int(maximum) * throttle >> 10, dirty};
}
walking_controller::walking_controller(chassis_profile const &stored, animation_list const &animation)
    : type{normalise_chassis(stored)}, thread{animation} {
  thread.set(type.field(16));
}
auto walking_controller::turn_tent(int speed, bool suppressed) const -> int {
  if(suppressed || speed < 45)
    return 0;
  int forward = type.field(4), above = std::min(speed, forward) - 45, half = (forward - 45) >> 1,
      turn = type.field(0);
  if(half <= 0)
    return 0;
  return half < above ? turn - turn * (above - half) / ((forward - 45 - half) * 2)
                      : turn * (above + half) / (half * 2);
}
void walking_controller::control(int16_t turn, int16_t desired, int16_t /*delta*/) {
  int16_t previous = current.speed;
  desired = std::clamp(desired, type.field(2), type.field(4));
  turn = std::clamp<int16_t>(turn, -256, 256);
  // Original acceleration steps are applied once per tick, without delta scaling.
  current.speed = approach(current.speed, desired, type.field(6)).first;
  bool suppress = update_gait(turn, previous);
  int speed = std::abs(int(current.speed));
  if(speed && speed < 45) {
    speed = 45;
    if(current.animation_rate && std::abs(int(current.animation_rate)) < 60)
      current.animation_rate = current.animation_rate < 1 ? -60 : 60;
  }
  int16_t desired_turn = wrap_word(int(wrap_word(1600 * turn_tent(speed, suppress) >> 10)) * turn >> 8);
  current.turn_rate = approach(current.turn_rate, desired_turn, type.field(8)).first;
  current.heading = wrap_word(int(current.heading) + current.turn_rate);
}
auto walking_controller::update_gait(int16_t turn, int16_t previous) -> bool {
  auto const &a = thread.state();
  int target = a.request, sequence = a.sequence;
  int speed = std::abs(int(current.speed)), old = std::abs(int(previous));
  int walk = type.field(12), run = type.field(14), stop_forward = type.field(16),
      stop_reverse = type.field(18), threshold = type.field(44), reverse = type.field(108),
      pivot = type.field(122);
  bool turning = sequence == pivot, stopping = sequence == stop_forward || sequence == stop_reverse,
       suppress{};
  if(speed && turning && !stopping) {
    speed = 0;
    turn = 0;
    current.speed = 0;
  }
  if(a.sequence != a.next_sequence) {
    current.speed = previous;
    return false;
  }
  if(old < speed) {
    if(stopping) {
      if(current.speed < 1) {
        current.speed = std::max<int16_t>(current.speed, -threshold);
        current.animation_rate = std::min<int16_t>(current.speed, -60);
      } else {
        current.speed = std::min<int16_t>(current.speed, threshold);
        current.animation_rate = std::max<int16_t>(current.speed, 60);
      }
      suppress = true;
      if(target != walk) {
        thread.set(current.speed < 0 ? stop_reverse : stop_forward);
        thread.target(walk);
      }
    } else if(sequence == walk) {
      current.animation_rate = current.speed;
      if(target == stop_forward || target == stop_reverse)
        thread.clear_target();
      if(current.speed > threshold && target != run)
        thread.target(run);
    } else {
      thread.clear_target();
      current.animation_rate = current.speed;
    }
  } else if(speed < old) {
    if(sequence == run) {
      if(speed < threshold) {
        current.speed = int16_t(previous < 1 ? reverse : threshold);
        current.animation_rate = current.speed;
        if(target != walk)
          thread.target(walk);
      } else {
        thread.clear_target();
        current.animation_rate = current.speed;
      }
    } else if(sequence == walk) {
      if(!speed) {
        current.animation_rate = 0;
        if(!stopping) {
          int stop = previous < 1 ? stop_reverse : stop_forward;
          if(target != stop)
            thread.target(stop);
          current.animation_rate = previous < 1 ? -100 : 100;
          suppress = true;
        }
      } else {
        current.animation_rate = current.speed;
        if(target == run)
          thread.clear_target();
      }
    }
  } else if(!speed) {
    int deflection = std::abs(int(turn));
    if(deflection < 51 || (!stopping && !turning)) {
      if(turning && !stopping && target != stop_forward) {
        thread.target(stop_forward);
        current.animation_rate = current.animation_rate < 1 ? -100 : 100;
      }
    } else if(turning)
      current.animation_rate = wrap_word(350 * int(turn) >> 10);
    else {
      if(target != pivot) {
        thread.set(turn < 0 ? stop_reverse : stop_forward);
        thread.target(pivot);
      }
      current.animation_rate = turn < 0 ? -100 : 100;
    }
  } else
    current.animation_rate = current.speed;
  return suppress;
}
void walking_controller::advance_animation(int16_t delta) {
  thread.set_rate(current.animation_rate);
  thread.seed({});
  thread.step(integrate(100, delta));
}
} // namespace earthsiege2

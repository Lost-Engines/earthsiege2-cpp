#include "locomotion.h"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto normalise_chassis(chassis_profile const &stored)->chassis_profile {
  auto result = stored;
  auto put{[&](size_t offset, int64_t value){
    uint16_t word = uint16_t(value);
    result.raw[offset] = uint8_t(word);
    result.raw[offset + 1] = uint8_t(word >> 8);
  }};
  if(!stored.field(78)) {
    if(!stored.field(194)) {
      throw std::runtime_error{"zero chassis stride divisor"};
    }
    int64_t scale = (int64_t(stored.field(196)) * 400 * 65536) / stored.field(194);
    for(size_t at : {2, 4, 44, 108}) {
      put(at, int64_t(stored.field(at)) * scale >> 16);
    }
    put(192, int(stored.field(4)) * 315 >> 10);
  }
  put(198, stored.field(4));
  return result;
}
auto centre_body_axes(int16_t heading, int16_t twist, int16_t target, int16_t speed)->body_centre_result {
  auto body_error = wrap_word(int(heading) - target);
  auto turret_error = wrap_word(int(heading) - twist - target);
  auto a = wrap_word(fixed_multiply(100, body_error, 10));
  auto b = wrap_word(fixed_multiply(70, turret_error, 10));
  int turn = int(a) * a >> 8;
  int counter = int(b) * b >> 8;
  bool done = turn < 30 && counter < 10;
  if(a < 0) {
    turn = -turn;
  }
  if(b < 0) {
    counter = -counter;
  }
  if(speed < 0) {
    turn = -turn;
  }
  return {wrap_word(turn), wrap_word(counter), done};
}
auto apply_throttle(int16_t throttle, int16_t steer, int16_t axis, chassis_profile const &p, bool incremental,
                    int16_t direction)->throttle_result {
  bool dirty{false};
  if(!incremental && direction) {
    int amount = std::abs(int(axis) - 256) * 2;
    throttle = wrap_word(amount < 100 ? 0 : amount * (direction < 0 ? -1 : 1));
    axis = 0;
    dirty = true;
  }
  if(direction < 0) {
    axis = wrap_word(-int(axis));
  }
  int absolute = std::min(std::abs(int(axis)), 32767);
  if((absolute > 60 && axis <= 0) || (absolute <= 60 && throttle >= 0)) {
    steer = wrap_word(-int(steer));
  }
  int16_t step = wrap_word(145 * -int(axis) >> 8);
  if(step) {
    dirty = true;
    int16_t value = wrap_word(int(throttle) + step);
    if(throttle && ((value < 0) != (throttle < 0))) {
      throttle = 0;
    } else {
      throttle = int16_t(std::clamp<int>(value, direction > 0 ? 0 : -1024, direction < 0 ? 0 : 1024));
    }
  }
  int16_t maximum = throttle < 0 ? wrap_word(-int(p.field(2))) : p.field(4);
  return {throttle, steer, int(maximum) * throttle >> 10, dirty};
}
walking_controller::walking_controller(chassis_profile const &stored, animation_list const &animation)
    : type{normalise_chassis(stored)},
      thread{animation} {
  thread.set(type.field(16));
}
auto walking_controller::turn_tent(int speed, bool suppressed) const->int {
  if(suppressed || speed < 45) {
    return 0;
  }
  int forward = type.field(4), above = std::min(speed, forward) - 45, half = (forward - 45) >> 1,
      turn = type.field(0);
  if(half <= 0) {
    return 0;
  }
  return half < above ? turn - turn * (above - half) / ((forward - 45 - half) * 2)
                      : turn * (above + half) / (half * 2);
}
void walking_controller::control(int16_t turn, int16_t desired, int16_t delta) {
  struct no_effects : gait_effects {
    void avoid(int16_t &, int16_t &, bool, gait_context const &) override {}
    void spread_damage(int16_t, int16_t) override {}
    void sound(int) override {}
  } effects;
  gait_context context;
  control(turn, desired, delta, context, effects);
}
void walking_controller::control(int16_t turn, int16_t desired, int16_t delta, gait_context &context,
                                 gait_effects &effects, bool ignore_obstacles) {
  if(context.immobile) {
    turn = 0;
    desired = 0;
  } else {
    context.backoff = countdown_long(context.backoff, delta);
    if(!context.backoff) {
      context.backing = false;
      if(context.normal && desired) {
        auto forward = rotate_vector({0, desired, 0}, context.body);
        auto along = wrap_long(int64_t((*context.normal)[0]) * forward[0] +
                               int64_t((*context.normal)[1]) * forward[1]);
        auto adjustment = wrap_word(along / 2400);
        if(desired < 0) {
          adjustment = wrap_word(-int(adjustment));
        }
        auto value = wrap_word(int(adjustment) + desired);
        bool flipped = (value < 1 || desired < 1) && (value >= 0 || desired >= 0);
        desired = flipped ? 0 : value;
      }
      desired = std::clamp(desired, type.field(2), type.field(4));
    } else {
      desired = context.backing ? type.field(2) : type.field(4);
    }
    if(!context.player) {
      effects.avoid(turn, desired, ignore_obstacles, context);
    }
  }
  if(context.legs_crippled || context.reactor_critical) {
    desired = wrap_word(fixed_multiply(400, desired, 10));
  } else if(context.legs_damaged || context.reactor_degraded) {
    desired = wrap_word(fixed_multiply(750, desired, 10));
  }
  if(context.turbo_engaged && current.speed && context.turbo_damage < 225) {
    int scale = 1024 - 204 * (context.turbo_damage / 51);
    auto bonus = fixed_multiply(fixed_multiply(scale, 1000, 10),
                                current.speed > 0 ? type.field(4) : type.field(2), 10);
    desired = wrap_word(int(desired) + int64_t(bonus));
  }
  int16_t previous = current.speed;
  turn = std::clamp<int16_t>(turn, -256, 256);
  // Original acceleration steps are applied once per tick, without delta scaling.
  current.speed = approach(current.speed, desired, type.field(6)).first;
  bool suppress = update_gait(turn, previous, context, effects);
  int speed = std::abs(int(current.speed));
  if(speed && speed < 45) {
    speed = 45;
    if(current.animation_rate && std::abs(int(current.animation_rate)) < 60) {
      current.animation_rate = current.animation_rate < 1 ? -60 : 60;
    }
  }
  int16_t desired_turn = wrap_word(int(wrap_word(1600 * turn_tent(speed, suppress) >> 10)) * turn >> 8);
  current.turn_rate = approach(current.turn_rate, desired_turn, type.field(8)).first;
  current.heading = wrap_word(int(current.heading) + current.turn_rate);
}
auto walking_controller::update_gait(int16_t &turn, int16_t previous, gait_context &context,
                                     gait_effects &effects)->bool {
  auto const &a{thread.state()};
  int target = a.request;
  int sequence = a.sequence;
  int speed = std::abs(int(current.speed));
  int old = std::abs(int(previous));
  int walk = type.field(12), run = type.field(14), stop_forward = type.field(16),
      stop_reverse = type.field(18), threshold = type.field(44), reverse = type.field(108),
      pivot = type.field(122);
  bool turning = sequence == pivot, stopping = sequence == stop_forward || sequence == stop_reverse,
       suppress{false};
  if(speed && turning && !stopping) {
    speed = 0;
    turn = 0;
    current.speed = 0;
  }
  if(a.sequence != a.next_sequence) {
    current.speed = previous;
    return false;
  }
  if(context.immobile && !turning) {
    auto death = type.field(68);
    if(sequence == death) {
      current.animation_rate = 120;
      if(!context.collapsed && a.frame == a.next_frame) {
        context.collapsed = true;
        effects.spread_damage(150, 120);
        effects.sound(41);
      }
    } else {
      if(target != death) {
        if(sequence == stop_reverse) {
          thread.set(stop_forward);
        }
        thread.target(death);
        if(!context.collapsed) {
          effects.sound(30);
        }
      }
      current.animation_rate = 100;
    }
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
      if(target == stop_forward || target == stop_reverse) {
        thread.clear_target();
      }
      if(current.speed > threshold && target != run) {
        thread.target(run);
      }
    } else {
      thread.clear_target();
      current.animation_rate = current.speed;
    }
  } else if(speed < old) {
    if(sequence == run) {
      if(speed < threshold) {
        current.speed = int16_t(previous < 1 ? reverse : threshold);
        current.animation_rate = current.speed;
        if(target != walk) {
          thread.target(walk);
        }
      } else {
        thread.clear_target();
        current.animation_rate = current.speed;
      }
    } else if(sequence == walk) {
      if(!speed) {
        current.animation_rate = 0;
        if(!stopping) {
          int stop = previous < 1 ? stop_reverse : stop_forward;
          if(target != stop) {
            thread.target(stop);
          }
          current.animation_rate = previous < 1 ? -100 : 100;
          suppress = true;
        }
      } else {
        current.animation_rate = current.speed;
        if(target == run) {
          thread.clear_target();
        }
      }
    }
  } else if(!speed) {
    int deflection = std::abs(int(turn));
    if(deflection < 51 || (!stopping && !turning)) {
      if(turning && !stopping) {
        if(target != stop_forward) {
          thread.target(stop_forward);
        }
        // Retail resets the exit rate even when the stop was already requested.
        // Resuming a turn briefly must not leave a slower rate on the next stop.
        current.animation_rate = current.animation_rate < 1 ? -100 : 100;
      }
    } else if(turning) {
      current.animation_rate = wrap_word(350 * int(turn) >> 10);
    } else {
      if(target != pivot) {
        thread.set(turn < 0 ? stop_reverse : stop_forward);
        thread.target(pivot);
      }
      current.animation_rate = turn < 0 ? -100 : 100;
    }
  } else {
    current.animation_rate = current.speed;
  }
  return suppress;
}
void walking_controller::advance_animation(int16_t delta) {
  thread.set_rate(current.animation_rate);
  thread.seed({});
  thread.step(integrate(100, delta));
}
} // namespace earthsiege2

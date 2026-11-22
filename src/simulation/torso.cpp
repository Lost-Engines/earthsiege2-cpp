#include "torso.h"
#include <algorithm>
#include <cstdlib>
#include "simulation/fixed_math.h"
#include "simulation/model_instance.h"
#include "simulation/model_math.h"
#include "simulation/projectile_motion.h"
namespace earthsiege2 {
namespace {
auto magnitude(int16_t x)->int {
  return std::min(std::abs(int(x)), 32767);
}
void axis_tick(int16_t &rate, int16_t &angle, int16_t axis, int16_t max_rate, int16_t acceleration,
               int16_t low, int16_t high, int16_t delta, std::optional<int16_t> snap) {
  auto before = angle;
  auto previous = rate;
  auto target = wrap_word(fixed_multiply(axis, max_rate, 8));
  if(magnitude(rate) < magnitude(target)) {
    rate = approach(rate, target, integrate(acceleration, delta)).first;
  } else {
    rate = previous = target;
  }
  auto moved = wrap_word(angle + integrate(wrap_word((int(previous) + rate) >> 1), delta));
  angle = std::clamp(moved, low, high);
  if(snap) {
    auto now = wrap_word(angle - *snap);
    auto then = wrap_word(before - *snap);
    if((now >= 0 && then < 0) || (now <= 0 && then > 0)) {
      angle = *snap;
      rate = 0;
    }
  }
}
} // anonymous namespace
torso_controller::torso_controller(model_rig const &rig) : profile{*rig.profile} {
  auto const &shape{std::get<shape_part>(rig.root->content)};
  if(!shape.animation) {
    return;
  }
  auto make{[&](int16_t sequence)->std::unique_ptr<animation_thread> {
    if(sequence < 0 || size_t(sequence) >= shape.animation->sequences.size()) {
      return {};
    }
    auto result = std::make_unique<animation_thread>(*shape.animation);
    result->set(sequence);
    return result;
  }};
  twist_thread = make(profile.field(26));
  pitch_thread = make(profile.field(34));
}
void torso_controller::twist(int16_t axis, int16_t delta, std::optional<int16_t> snap) {
  axis_tick(state.twist_rate, state.twist, axis, profile.field(28), profile.field(30),
            wrap_word(-profile.field(32)), profile.field(32), delta, snap);
  if(twist_thread) {
    twist_thread->seek(profile.field(26), uint16_t(state.twist) >> 2);
  }
}
void torso_controller::pitch(int16_t axis, int16_t delta, std::optional<int16_t> snap) {
  axis_tick(state.pitch_rate, state.pitch, axis, profile.field(36), profile.field(38), profile.field(42),
            profile.field(40), delta, snap);
  if(pitch_thread) {
    pitch_thread->seek(profile.field(34), uint16_t(state.pitch) >> 2);
  }
}
void torso_controller::centre(int16_t delta) {
  twist(-std::clamp(fixed_multiply(250, state.twist, 10), -256, 256), delta, 0);
  pitch(-std::clamp(fixed_multiply(250, state.pitch, 10), -256, 256), delta, 0);
}
auto torso_controller::track(vec3<int32_t> const &point, model_transform const &body,
                             model_transform const &camera, int16_t eye_lift, int16_t delta, int32_t *range)
->vec2<int16_t> {
  // DBSIM rounds after each inverse transform. Composing the frames first changes aiming.
  auto local = transform_point(transform_point(point, inverse_transform(body)), inverse_transform(camera));
  local[2] = wrap_long(int64_t(local[2]) - eye_lift);
  if(range) {
    *range = fast_distance(local);
  }
  auto error = aim_angles({}, local);
  auto demand{[&](int16_t error, int band){
    auto value = fixed_multiply(250, error, 10);
    if(local[1] > 50000 && magnitude(error) < 1000) {
      value = magnitude(error) < band ? 0 : fixed_multiply(700, value, 10);
    }
    return std::clamp(value, -256, 256);
  }};
  int16_t yaw = -demand(error[2], 50);
  int16_t up = demand(error[0], 85);
  twist(wrap_word(fixed_multiply(magnitude(yaw), yaw, 8)), delta, wrap_word(state.twist - error[2]));
  pitch(wrap_word(fixed_multiply(magnitude(up), up, 8)), delta, wrap_word(state.pitch + error[0]));
  return {error[2], error[0]};
}
void torso_controller::pose(model_instance &instance) const {
  if(twist_thread) {
    twist_thread->apply(instance);
  }
  if(pitch_thread) {
    pitch_thread->apply(instance);
  }
  instance.update();
}
} // namespace earthsiege2

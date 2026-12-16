#include "walking.h"
#include <algorithm>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto ram_step(walking_state &s, animation_thread &thread, model_instance &pose, chassis_profile const &type,
              int16_t delta, walking_contacts &contacts)->bool {
  if(!s.cached) {
    s.body = rotation_transform(s.angles);
    s.cached = true;
  }
  thread.set_rate(s.rate);
  thread.seed({});
  thread.step(integrate(100, delta));
  auto root = thread.world();
  pose.seed_root(root);
  thread.apply(pose);
  contacts.animate(pose);
  s.body.translation = s.position;
  s.position = transform_point(root.translation, s.body);
  auto turn = transform_angles(root);
  for(size_t i{0}; i < 3; ++i) {
    s.angles[i] = wrap_word(int(s.angles[i]) + turn[i]);
  }
  s.cached = false;
  s.position[2] = wrap_long(int64_t(contacts.height(s.position)) + type.field(20));
  contacts.feet(s, pose);
  return contacts.blocked(s, pose);
}
void walk_step(walking_state &s, animation_thread &thread, model_instance &pose, chassis_profile const &type,
               int16_t delta, random_state &random, walking_contacts &contacts) {
  if(!s.cached) {
    s.body = rotation_transform(s.angles);
    s.cached = true;
  }
  if(s.player) {
    s.saved_position = s.position;
  }
  auto saved_thread = thread;
  auto saved_pose = pose;
  auto position = s.position;
  auto body = s.body;
  auto restore{[&]{
    thread.restore(saved_thread);
    pose.restore(saved_pose);
    s.position = position;
    s.body = body;
    s.cached = true;
  }};
  auto advance{[&]{
    thread.set_rate(s.rate);
    thread.seed({});
    thread.step(integrate(100, delta));
    auto root = thread.world();
    pose.seed_root(root);
    thread.apply(pose);
    contacts.animate(pose);
    if(!s.cached) {
      s.body = rotation_transform(s.angles);
    }
    s.body.translation = s.position;
    s.position = transform_point(root.translation, s.body);
    auto turn = transform_angles(root);
    for(size_t i{0}; i < 3; ++i) {
      s.angles[i] = wrap_word(int(s.angles[i]) + turn[i]);
    }
    s.cached = false;
  }};
  advance();
  if(s.player && s.sliding) {
    for(size_t i{0}; i < 2; ++i) {
      s.position[i] = wrap_long(int64_t(s.position[i]) + s.slide_velocity[i]);
    }
  }
  s.position[2] = wrap_long(int64_t(contacts.height(s.position)) + type.field(20));
  if(contacts.blocked(s, pose)) {
    restore();
    if(s.player) {
      contacts.local_sound(41);
    } else {
      s.unstick = 10000;
      s.bias = random.next() & 1 ? -5000 : 5000;
      s.backing = s.speed > 0;
    }
    s.throttle = 0;
    s.throttle_dirty = true;
    if(thread.state().flags & 2) {
      thread.set(type.field(16));
    } else {
      s.speed = std::clamp(wrap_word(-int(s.speed)), type.field(108), type.field(4));
      s.rate = wrap_word(-int(s.rate));
      advance();
      if(contacts.blocked(s, pose)) {
        restore();
        s.speed = 0;
      }
    }
  }
  contacts.feet(s, pose);
}
} // namespace earthsiege2

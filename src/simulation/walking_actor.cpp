#include "walking_actor.h"
#include "fixed_math.h"
#include "model_math.h"
namespace earthsiege2 {
walking_actor::walking_actor(chassis_profile const &profile, animation_list const &animation,
                             vec3<int32_t> position, vec3<int16_t> angles, bool player)
    : gait(profile, animation) {
  motion.position = position;
  motion.angles = angles;
  motion.player = player;
  gait.state().heading = angles[2];
}
void walking_actor::sync_from_gait() {
  motion.speed = gait.state().speed;
  motion.rate = gait.state().animation_rate;
  motion.angles[2] = gait.state().heading;
  motion.cached = false;
}
void walking_actor::move(model_instance &pose, int16_t delta, random_state &random,
                         walking_contacts &contacts) {
  walk_step(motion, gait.playback(), pose, gait.profile(), delta, random, contacts);
  gait.state().speed = motion.speed;
  gait.state().animation_rate = motion.rate;
  gait.state().heading = motion.angles[2];
}
auto walking_actor::ram_move(model_instance &pose, int16_t delta, walking_contacts &contacts) -> bool {
  auto hit = ram_step(motion, gait.playback(), pose, gait.profile(), delta, contacts);
  gait.state().speed = motion.speed;
  gait.state().animation_rate = motion.rate;
  gait.state().heading = motion.angles[2];
  return hit;
}
void walking_actor::drive(int16_t turn, int16_t desired, int16_t delta, gait_context &context,
                          gait_effects &effects, bool ignore_obstacles) {
  if(!motion.cached) {
    motion.body = rotation_transform(motion.angles);
    motion.cached = true;
  }
  context.player = motion.player;
  context.body = motion.body;
  context.backoff = motion.unstick;
  context.backing = motion.backing;
  gait.state().speed = motion.speed;
  gait.state().heading = motion.angles[2];
  gait.state().animation_rate = motion.rate;
  gait.control(turn, desired, delta, context, effects, ignore_obstacles);
  motion.unstick = context.backoff;
  motion.backing = context.backing;
  sync_from_gait();
}
void walking_actor::pilot(int16_t turn, int16_t axis, int16_t delta, gait_context &context,
                          gait_effects &effects, bool incremental, int16_t direction) {
  auto command = apply_throttle(motion.throttle, turn, axis, gait.profile(), incremental, direction);
  motion.throttle = command.throttle;
  motion.throttle_dirty = motion.throttle_dirty || command.dirty;
  drive(command.steer, wrap_word(command.desired_speed), delta, context, effects);
}
} // namespace earthsiege2

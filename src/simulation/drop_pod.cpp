#include "drop_pod.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto launch_drop_pod(vec3<int32_t> const &target, int group, random_state &random)->drop_pod {
  drop_pod p;
  p.group = group;
  p.heading = wrap_word(random.next());
  int run = random.bounded(25000) + 70000;
  int ticks = run / 2000;
  int height = ((ticks * ticks) >> 1) * 50;
  auto rotation = rotation_transform({0, 0, p.heading});
  auto offset = rotate_vector({0, -run, 0}, rotation);
  for(size_t i{0}; i < 3; ++i) {
    p.position[i] = wrap_long(int64_t(target[i]) + offset[i]);
  }
  p.position[2] = wrap_long(int64_t(target[2]) + height);
  auto velocity = rotate_vector({0, 2000, 0}, rotation);
  p.velocity = {wrap_word(velocity[0]), wrap_word(velocity[1]), wrap_word(-height / ticks)};
  // The constructor leaves pitch at zero; the first flight tick sets it.
  return p;
}
auto tick_drop_pod(drop_pod &p, int16_t delta, uint16_t count, vec3<int32_t> const &camera,
                   drop_pod_world &world)->bool {
  if(!p.landed) {
    auto next = p.position;
    // Flight velocity is per tick; only the opening animation uses delta.
    for(size_t i{0}; i < 3; ++i) {
      next[i] = wrap_long(int64_t(next[i]) + p.velocity[i]);
    }
    p.pitch = direction_angle(2000, p.velocity[2]);
    if(!p.whistled && next[2] < 50000) {
      world.sound(0x2f, camera);
      p.whistled = true;
    }
    auto floor = world.ground(next);
    if(next[2] < floor) {
      p.landed = true;
      p.pitch = 0;
      next[2] = floor;
      world.sound(0x30, camera);
      if(world.blast(next, 3000, 10000)) {
        p.obstructed = true;
      }
    }
    p.position = next;
    return false;
  }
  int frame = p.progress >> 10;
  if(frame < int(count)) {
    p.frame = uint16_t(frame);
    p.progress = wrap_long(int64_t(p.progress) + integrate(1500, delta));
    return false;
  }
  if(p.group >= 0) {
    if(!p.obstructed) {
      world.release_group(p.group, p.position);
    }
    world.mark_ground(3, p.position);
  }
  return true;
}
} // namespace earthsiege2

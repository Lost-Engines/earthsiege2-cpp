#include "effect_motion.h"
#include <stdexcept>
#include "simulation/fixed_math.h"
#include "simulation/projectile_motion.h"
namespace earthsiege2 {
void throw_debris_group(debris_group const &group, model_transform const &frame, debris_launch const &launch,
                        random_state &random,
                        std::function<debris_state *(debris_piece const &)> const &allocate) {
  auto emit{[&](debris_piece const &p){
    auto state = allocate(p);
    if(!state) {
      return;
    }
    state->position = frame.translation;
    state->child = int8_t(p.child_group);
    state->death_effect = p.death_effect;
    state->timer = random.bounded(30000) + 2000;
    vec3<int16_t> orientation{};
    if(p.orientation != -1 || p.bearing != -1) {
      orientation =
          transform_angles(compose_transforms(rotation_transform({0, 0, wrap_word(p.orientation)}), frame));
    }
    auto bearing = p.bearing == -1 ? random.next() : wrap_word(orientation[2] + p.bearing - p.orientation);
    auto pitch = wrap_word(random.bounded(wrap_word(launch.pitch_max - launch.pitch_min)) + launch.pitch_min);
    launch_debris(*state, p.mass, pitch, bearing, launch.speed, launch.carrier, random);
    if(p.orientation != -1) {
      state->angles = orientation;
    }
  }};
  if(group.throw_count == 0) {
    for(auto const &p : group.pieces) {
      emit(p);
    }
  } else {
    int16_t total{0};
    for(auto const &p : group.pieces) {
      total = wrap_word(total + p.weight);
    }
    for(int i{0}; i < group.throw_count; ++i) {
      auto draw = random.bounded(total);
      for(auto const &p : group.pieces) {
        if(draw <= p.weight) {
          emit(p);
          break;
        }
        draw = wrap_word(draw - p.weight);
      }
    }
  }
}
void throw_weapon_debris(debris_state &s, model_transform const &mount, vec3<int32_t> const &aim_point,
                         int16_t pitch, bool burst, random_state &random) {
  s.position = mount.translation;
  s.child = burst ? 2 : -1;
  s.death_effect = burst ? 20 : -1;
  s.timer = random.bounded(30000) + 2000;
  auto bearing = aim_angles(aim_point, s.position)[2];
  launch_debris(s, 1200, pitch, bearing, 420, {}, random);
  s.angles = transform_angles(mount);
}
void launch_debris(debris_state &s, int16_t mass, int16_t pitch, int16_t yaw, int16_t scale,
                   vec3<int32_t> const &carrier, random_state &random) {
  if(!mass) {
    throw std::runtime_error{"debris has zero mass"};
  }
  int16_t speed = wrap_word((int(scale) * 1024) / mass);
  int16_t horizontal = wrap_word(fixed_multiply(speed, model_cosine(pitch), 14));
  s.angles = {0, 0, yaw};
  s.velocity = {wrap_word(fixed_multiply(horizontal, model_cosine(yaw + 16384), 14) + carrier[0]),
                wrap_word(fixed_multiply(horizontal, model_cosine(yaw), 14) + carrier[1]),
                wrap_word(fixed_multiply(speed, model_cosine(pitch - 16384), 14) + carrier[2])};
  s.spin = wrap_word(fixed_multiply(-1700, random.next() & 1023, 10) - 800);
}
auto tick_debris(debris_state &s, int16_t delta, bool moon, int detail, debris_world &world)->bool {
  s.angles[0] = wrap_word(s.angles[0] + integrate(s.spin, delta));
  auto before = s.velocity;
  s.velocity[2] = wrap_word(s.velocity[2] + integrate(moon ? -10 : -32, delta));
  for(size_t i{0}; i < 2; ++i) {
    s.velocity[i] = wrap_word(s.velocity[i] - integrate(fixed_multiply(30, s.velocity[i], 10), delta));
  }
  for(size_t i{0}; i < 3; ++i) {
    s.position[i] = wrap_long(int64_t(s.position[i]) + (wrap_word(before[i] + s.velocity[i]) >> 1));
  }
  int floor = wrap_word(world.height(s.position)) + fixed_multiply(500, s.radius, 10);
  bool done{false};
  if(s.position[2] < floor) {
    s.position[2] = floor;
    s.velocity[2] = wrap_word(-fixed_multiply(450, s.velocity[2], 10));
    s.timer = 0;
    done = s.velocity[2] < 45;
  }
  if(s.child >= 0) {
    if(!done) {
      s.timer = countdown_long(s.timer, delta);
    }
    if(done || !s.timer) {
      if(s.death_effect >= 0 && world.effect_available()) {
        world.impact(s.death_effect, s.position);
      }
      if(detail) {
        world.debris(s.child, s.position, 3000, 8000, 320);
      }
      done = true;
    }
  }
  return done;
}
auto tick_fire(fire_state &s, int frames, int16_t delta, fire_attachment const &a,
               vec3<int32_t> const &camera, int32_t &closest)->fire_tick_result {
  s.timer = countdown(s.timer, delta);
  if(!s.timer) {
    if(frames <= 0) {
      throw std::runtime_error{"fire has no animation frames"};
    }
    s.timer = 64;
    s.frame = (s.frame + 1) % frames;
    if(!s.frame) {
      s.loops = wrap_word(s.loops - 1);
    }
  }
  if(a.cluster < 0 && a.origin) {
    s.position = a.owner.translation;
  } else {
    auto local = vector_cast<int32_t>(a.local);
    if(a.cluster >= 0) {
      auto bone = a.bone.value_or(model_transform{});
      local = a.origin ? bone.translation : transform_point(local, bone);
    }
    s.position = transform_point(local, a.owner);
  }
  uint32_t square{0};
  for(size_t i{0}; i < 3; ++i) {
    int64_t d = wrap_long(int64_t(camera[i]) - s.position[i]);
    square += uint32_t(d * d);
  }
  // Original distance uses the integer square root of the wrapping 32-bit sum.
  uint32_t root{0};
  uint32_t bit = 1u << 30;
  while(bit > square) {
    bit >>= 2;
  }
  for(; bit; bit >>= 2) {
    if(square >= root + bit) {
      square -= root + bit;
      root = (root >> 1) + bit;
    } else {
      root >>= 1;
    }
  }
  bool moved = int32_t(root) < closest;
  if(moved) {
    closest = root;
  }
  return {s.loops == 0, moved};
}
auto tick_explosion(explosion_state &s, int sequence, int frames, int16_t interval, int16_t delta)->bool {
  s.timer = countdown(s.timer, delta);
  if(s.timer) {
    return false;
  }
  if(sequence < 0) {
    return true;
  }
  if(frames <= 0) {
    throw std::runtime_error{"explosion has no animation frames"};
  }
  s.frame = (s.frame + 1) % frames;
  if(!s.frame) {
    return true;
  }
  s.timer = interval;
  return false;
}
} // namespace earthsiege2

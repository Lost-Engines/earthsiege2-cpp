#include "projectile_motion.h"
#include <algorithm>
#include <stdexcept>
#include "fixed_math.h"
#include "navigation.h"
namespace earthsiege2 {
namespace {
auto difference(vec3<int32_t> const &a, vec3<int32_t> const &b)->vec3<int32_t> {
  vec3<int32_t> result;
  for(size_t i{0}; i < 3; ++i) {
    result[i] = wrap_long(int64_t(a[i]) - b[i]);
  }
  return result;
}
auto ray_for(travelling_shot const &s, projectile_type const &p, int16_t delta, int16_t slack, int16_t kind)
->projectile_ray {
  projectile_ray r;
  r.frame = rotation_transform(s.angles);
  r.frame.translation = s.position;
  r.length = integrate(s.speed, delta);
  r.slack = slack;
  r.armour = p.armour_damage;
  r.shield = p.shield_damage;
  r.splash = p.splash;
  r.owner = s.owner;
  r.shot_type = kind;
  std::copy(p.shield_effects.begin(), p.shield_effects.end(), r.effects.begin());
  std::copy(p.ground_effects.begin(), p.ground_effects.end(), r.effects.begin() + 4);
  std::copy(p.armour_effects.begin(), p.armour_effects.end(), r.effects.begin() + 8);
  return r;
}
void animate(travelling_shot &s, std::span<int16_t const> counts, int16_t delta, int16_t interval,
             size_t sequence) {
  if(!interval) {
    return;
  }
  s.timer = countdown(s.timer, delta);
  if(!s.timer) {
    s.timer = interval;
    if(sequence >= counts.size() || counts[sequence] <= 0) {
      throw std::runtime_error{"invalid projectile animation"};
    }
    s.cells.at(sequence) = int16_t((s.cells.at(sequence) + 1) % counts[sequence]);
  }
}
} // anonymous namespace
auto aim_angles(vec3<int32_t> const &position, vec3<int32_t> const &target)->vec3<int16_t> {
  auto d = difference(target, position);
  auto yaw = wrap_word(direction_angle(d[0] || d[1] ? d[0] : 1, d[1]) - 16384);
  return {direction_angle(fast_distance_2d(d[0], d[1]), d[2]), 0, yaw};
}
auto spawn_bullet(int16_t subtype, vec3<int32_t> position, vec3<int16_t> angles, std::optional<int16_t> power,
                  int16_t speed, bool flyer, int target, int owner, bullet_type const &t,
                  std::span<projectile_type const> projectiles, std::span<int16_t const> counts,
                  random_state &random, projectile_world &world)->bullet_state {
  bullet_state s;
  s.subtype = subtype;
  s.projectile = find_projectile(projectiles, 2, subtype);
  s.position = position;
  s.angles = angles;
  for(auto i : {0, 2}) {
    s.angles[i] = wrap_word(s.angles[i] + ((t.scatter * 2) & random.next()) - t.scatter);
  }
  s.speed = wrap_word(projectiles[s.projectile].speed + (flyer ? speed : (speed * 2000) >> 10));
  s.power = power.value_or(0);
  s.timer = t.interval;
  s.target = power && subtype == 9 ? target : -1;
  s.owner = owner;
  s.rate = t.lifetime_rate ? int16_t(1024 / t.lifetime) : 0;
  s.cells.resize(counts.size());
  world.sound(t.fire_sound + 10, position);
  return s;
}
auto tick_bullet(bullet_state &s, bullet_type const &t, projectile_type const &p,
                 std::span<int16_t const> counts, int16_t delta, int difficulty, int side,
                 projectile_target const &target, projectile_world &world)->bool {
  animate(s, counts, delta, t.interval, 0);
  s.age = wrap_word(s.age + integrate(512, delta));
  if(s.age > t.lifetime * 512) {
    return true;
  }
  int16_t yaw_error{0};
  if(s.target != -1) {
    auto desired = aim_angles(s.position, target.aim);
    yaw_error = wrap_word(desired[2] - s.angles[2]);
    for(auto i : {0, 2}) {
      s.angles[i] = wrap_word(
          s.angles[i] + integrate(std::clamp<int>(wrap_word(desired[i] - s.angles[i]), -640, 640), delta));
    }
  }
  auto r = ray_for(s, p, delta, t.clip_radius, 5);
  auto next = transform_point({0, r.length, 0}, r.frame);
  if(s.power) {
    r.armour = wrap_word((r.armour * s.power) >> 10);
    r.shield = wrap_word((r.shield * s.power) >> 10);
  }
  if(s.subtype == 9) {
    bool proximity = s.target != -1 && std::abs(int(yaw_error)) > 16384 &&
                     fast_distance(difference(target.origin, s.position)) < 2000;
    auto damage = r.armour;
    r.stashed_armour = damage;
    r.armour = r.shield = r.splash = 0;
    if(proximity || world.hit(r)) {
      static std::array<int, 4> constexpr friendly{3500, 2800, 2100, 1400};
      static std::array<int, 4> constexpr enemy{300, 600, 800, 1000};
      world.blast(s.position, 4000,
                  wrap_word((damage * (side == 0 ? friendly.at(difficulty) : enemy.at(difficulty))) >> 10),
                  s.owner, -1);
      return true;
    }
  } else if(world.hit(r)) {
    return true;
  }
  s.position = next;
  return false;
}
auto nearest_rocket_component(vec3<int32_t> const &position, vec3<int16_t> const &angles,
                              std::span<rocket_component const> components)->int16_t {
  int best{-1};
  int score = 1 << 24;
  for(size_t i{0}; i < components.size(); ++i) {
    if(components[i].alive) {
      auto aim = aim_angles(position, components[i].position);
      int cost = angle_magnitude(aim[0] - angles[0]) + angle_magnitude(aim[2] - angles[2]);
      if(cost < score) {
        best = int(i);
        score = cost;
      }
    }
  }
  return int16_t(best);
}
auto spawn_rocket(int16_t subtype, vec3<int32_t> position, vec3<int16_t> angles, int16_t speed, bool player,
                  bool lock, int target, int owner_kind, int owner, rocket_type const &t,
                  std::span<projectile_type const> projectiles, std::span<int16_t const> counts,
                  int16_t component, std::array<int16_t, 3> recycled, projectile_world &world)
->rocket_state {
  rocket_state s;
  s.subtype = subtype;
  s.projectile = find_projectile(projectiles, 0, subtype);
  s.position = position;
  s.angles = angles;
  s.speed = wrap_word(500 + speed);
  s.timer = recycled[0];
  s.beep = recycled[2];
  s.target = lock || owner_kind != 0 || (!player && subtype == 3) ? target : -1;
  s.component = s.target != -1 ? component : recycled[1];
  s.owner = owner;
  s.tracked = player;
  s.cells.resize(counts.size());
  world.sound(t.fire_sound + 10, position);
  return s;
}
auto tick_rocket(rocket_state &s, rocket_type const &t, projectile_type const &p,
                 std::span<int16_t const> counts, int16_t delta, rocket_context const &c, rocket_input &input,
                 projectile_world &world)->bool {
  animate(s, counts, delta, t.interval, size_t(t.sequence));
  s.age = wrap_word(s.age + 1);
  bool done = s.age > t.lifetime;
  if(!done) {
    s.speed =
        std::min(wrap_word((wrap_word(s.speed + integrate(t.acceleration, delta)) + s.speed) >> 1), p.speed);
    if(c.player && s.subtype == 3) {
      input.driving = true;
      if(input.held) {
        s.angles[2] = wrap_word(s.angles[2] - integrate((1280 * input.axes[0]) >> 8, delta));
        s.angles[0] = wrap_word(s.angles[0] + integrate((1280 * input.axes[1]) >> 8, delta));
        input.held = false;
        input.axes = {0, 0};
      } else {
        s.target = -1;
        s.subtype = 0;
      }
    } else if(s.target != -1 && (!c.player || s.target == c.selected) &&
              (s.subtype != 2 || c.emitting || c.jamming)) {
      auto desired = aim_angles(s.position, c.aim);
      vec3<int16_t> error;
      for(size_t i{0}; i < 3; ++i) {
        error[i] = wrap_word(desired[i] - s.angles[i]);
      }
      if(s.subtype == 3) {
        s.owner_eo = true;
      } else if(s.subtype != 2 && c.spoof) {
        for(auto i : {2, 0}) {
          if(error[i] >= -3072 && error[i] < 3072) {
            error[i] = wrap_word(error[i] + (error[i] < 0 ? 3072 : -3072));
          }
        }
      }
      for(auto i : {0, 2}) {
        s.angles[i] = wrap_word(s.angles[i] + integrate(std::clamp<int>(error[i], -1280, 1280), delta));
      }
    }
    auto ray = ray_for(s, p, delta, t.slack, p.subtype);
    if(world.hit(ray)) {
      done = true;
    } else {
      s.position = transform_point({0, ray.length, 0}, ray.frame);
    }
  }
  if(done) {
    if(c.player && s.subtype == 3) {
      s.latched = {1, 1};
      input.held = false;
    }
    if(s.tracked && s.age < t.lifetime) {
      s.strike = true;
    }
  }
  if(!c.player) {
    if(fast_distance(difference(s.position, c.camera)) < 40000) {
      if(!s.beep) {
        world.beep(50);
      }
      s.beep = 1;
    } else {
      s.beep = 0;
    }
  }
  return done;
}
} // namespace earthsiege2

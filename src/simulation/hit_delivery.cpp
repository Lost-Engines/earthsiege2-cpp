#include "hit_delivery.h"
#include <algorithm>
#include "fixed_math.h"
namespace earthsiege2 {
namespace {
auto find(std::span<hit_body> bodies, int id)->hit_body * {
  auto at = std::ranges::find(bodies, id, &hit_body::id);
  return at == bodies.end() ? nullptr : &*at;
}
} // anonymous namespace
auto deliver_shot(std::span<hit_body> bodies, projectile_ray &ray, int excluded, int difficulty,
                  int warning_wingman, random_state &random, hit_world &world)->sweep_result {
  auto *owner = find(bodies, ray.owner);
  sweep_result result;
  result.inverse = inverse_transform(ray.frame);
  auto ground = world.terrain(ray);
  bool hit{false};
  bool object_hit{false};
  int obstacle{-1};
  if(owner) {
    static std::array<int, 4> constexpr friendly{3500, 2800, 2100, 1400};
    static std::array<int, 4> constexpr enemy{300, 600, 800, 1000};
    int scale = owner->side == 0 ? friendly.at(difficulty) : enemy.at(difficulty);
    ray.armour = wrap_word((ray.armour * scale) >> 10);
    ray.shield = wrap_word((ray.shield * scale) >> 10);
  }
  if(ground && *ground < ray.length) {
    ray.length = *ground;
    hit = true;
    obstacle = -2;
  }
  for(auto &b : bodies) {
    if(b.id == ray.owner || b.id == excluded || b.waiting) {
      continue;
    }
    auto distance = world.receive(b, ray, result.inverse);
    if(!distance) {
      continue;
    }
    if(owner) {
      bool friendly = owner->side == b.side;
      if(b.id == owner->target) {
        result.engaged = true;
        obstacle = -1;
        if(b.action && !b.action_blocked) {
          world.engage(b.id);
        }
      } else {
        obstacle = b.id;
      }
      if(!b.destroyed && (friendly || !(b.unarmed || b.immobile))) {
        if(owner->player && friendly && b.group != owner->group) {
          auto *wingman = find(bodies, warning_wingman);
          if(wingman && combat_distance(*wingman, *owner) < 30000) {
            world.friendly_warning(wingman->id);
          }
        }
        world.taking_fire(b.id, owner->id, ray.armour);
      }
    }
    ray.length = distance;
    hit = object_hit = true;
    if(ray.length < 500) {
      break;
    }
  }
  if(hit) {
    auto point = transform_point({0, ray.length, 0}, ray.frame);
    if(!object_hit && world.effect_available()) {
      world.effect(ray.effects[4 + (random.next() & 3)], point, -1);
    }
    if(obstacle != -1 && owner) {
      auto *target = find(bodies, owner->target);
      if(target) {
        auto x = wrap_long(int64_t(point[0]) - owner->position[0]),
             y = wrap_long(int64_t(point[1]) - owner->position[1]);
        auto error = wrap_word(point_bearing(point, owner->position) -
                               point_bearing(target->position, owner->position));
        if(fast_distance_2d(x, y) < combat_distance(*owner, *target) && error < 8192) {
          world.blocked(owner->id, obstacle);
        }
      }
    }
    result.distance = wrap_long(int64_t(ray.length) + 1);
  }
  return result;
}
auto deliver_blast(std::span<hit_body const> bodies, vec3<int32_t> const &centre, int32_t radius,
                   int16_t damage, int owner, int excluded, hit_world &world)->bool {
  bool hit{false};
  for(auto const &b : bodies) {
    if(b.waiting || b.id == excluded) {
      continue;
    }
    vec3<int32_t> delta;
    for(size_t i{0}; i < 3; ++i) {
      delta[i] = wrap_long(int64_t(b.position[i]) - centre[i]);
    }
    if(fast_distance(delta) - b.radius < radius) {
      world.blast_damage(b.id, damage, centre, wrap_word(radius), owner);
      hit = true;
    }
  }
  return hit;
}
} // namespace earthsiege2

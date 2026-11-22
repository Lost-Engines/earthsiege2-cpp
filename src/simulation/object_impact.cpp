#include "object_impact.h"
#include <stdexcept>
#include "fixed_math.h"
namespace earthsiege2 {
namespace {
auto wreck(object_impact_state const &s)->bool {
  return s.hulk != -1 && s.stages < 2 && s.dead;
}
auto distance(vec3<int32_t> const &a, vec3<int32_t> const &b)->int32_t {
  vec3<int32_t> delta;
  for(size_t i = 0; i < 3; ++i) {
    delta[i] = wrap_long(int64_t(a[i]) - b[i]);
  }
  return fast_distance(delta);
}
} // anonymous namespace
void blast_object(object_impact_state &s, impact_kind kind, std::span<int16_t const> active, int16_t damage,
                  vec3<int32_t> const &centre, int16_t radius, int attacker, random_state &random,
                  object_impact_world &world) {
  if(kind == impact_kind::building) {
    if(s.invulnerable || wreck(s) || !s.spheres) {
      return;
    }
    for(size_t i = 0; i < active.size(); ++i) {
      if(active[i]) {
        random.next();
        auto d = distance(world.component_position(i), centre);
        if(d < radius) {
          world.damage(int16_t(i), wrap_word((int64_t(radius - d) * damage) / radius), attacker);
        }
      }
    }
  } else {
    if(!radius) {
      throw std::runtime_error{"zero-radius flyer blast"};
    }
    auto d = distance(centre, s.position) - s.body_radius;
    world.damage(0, wrap_word((int64_t(radius - d) * damage) / radius), attacker);
  }
}
auto hit_object(object_impact_state &s, impact_kind kind, projectile_ray &ray, random_state &random,
                object_impact_world &world)->int32_t {
  if(kind == impact_kind::flyer && s.spectator) {
    return 0;
  }
  int32_t at{};
  int16_t component = -1;
  auto armour = ray.armour;
  if(kind == impact_kind::building && (wreck(s) || !s.spheres)) {
    auto volume = world.volume(ray);
    if(volume) {
      ray.length = *volume;
      at = wrap_long(int64_t(*volume) + 1);
      if(!armour && !ray.shield) {
        armour = s.stash;
      }
    }
  } else {
    if(distance(s.position, ray.frame.translation) > ray.length + ray.slack + s.shape_radius) {
      return 0;
    }
    if(auto hit = world.collision(ray)) {
      at = wrap_long(int64_t(hit->distance) + 1);
      component = hit->component;
    }
  }
  if(!at) {
    return 0;
  }
  auto position = transform_point({0, at, 0}, ray.frame);
  int index{};
  if(kind == impact_kind::flyer) {
    index = 8 + (random.next() & 3);
  }
  if(kind == impact_kind::flyer || !s.dead) {
    world.damage(component, armour, ray.owner);
  }
  if(world.effect_available()) {
    if(kind == impact_kind::building) {
      index = 8 + (random.next() & 3);
    }
    // Flyer_ReceiveDirectHit uses literal explosion type 10 after death,
    // not entry 10 in the incoming projectile's effect table.
    auto effect = kind == impact_kind::flyer && s.dead ? 10 : ray.effects[index];
    world.effect(effect, position, kind == impact_kind::building);
  }
  if(kind == impact_kind::flyer) {
    world.debris(s.dead ? 3 : 1, position);
  } else if((random.next() & 4095) < 1025) {
    world.debris(1, position);
  }
  return at;
}
} // namespace earthsiege2

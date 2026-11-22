#include "herc_impact.h"
#include <algorithm>
#include "fixed_math.h"
#include "mission_results.h"
#include "navigation.h"
namespace earthsiege2 {
namespace {
auto difference(vec3<int32_t> const &a, vec3<int32_t> const &b)->vec3<int32_t> {
  vec3<int32_t> result;
  for(size_t i = 0; i < 3; ++i) {
    result[i] = wrap_long(int64_t(a[i]) - b[i]);
  }
  return result;
}
} // anonymous namespace
auto intersect_shield(shield_state &s, model_transform const &frame, int32_t length, int16_t height,
                      int16_t radius, int16_t &incoming)->int32_t {
  auto c = transform_point({0, 0, height}, frame);
  auto off = fast_distance_2d(c[0], c[2]);
  if(uint32_t(c[1]) >= uint32_t(length) || uint16_t(off + radius) >= uint16_t(radius * 2)) {
    return 0;
  }
  auto &side = inverse_transform(frame).translation[1] > 0 ? s.front : s.rear;
  auto absorbed = std::min(incoming, side);
  incoming = wrap_word(incoming - absorbed);
  side = wrap_word(side - absorbed);
  auto reach = wrap_word(radius - off);
  return reach >= c[1] ? 1 : wrap_long(int64_t(c[1]) - reach + 1);
}
void blast_herc(herc_health_state &h, herc_impact_context const &c, int16_t amount,
                vec3<int32_t> const &centre, int16_t radius, int attacker, random_state &random,
                herc_impact_world &world) {
  auto angle = wrap_word(point_bearing(centre, h.position) - c.angles[2]);
  auto overflow = hit_shield(h.shields, std::abs(int(angle)) < 16384, amount);
  if(overflow <= 0) {
    return;
  }
  for(size_t i = 0; i < h.components.active.size(); ++i) {
    if(!h.components.active[i] || (random.next() & 4095) >= 2050) {
      continue;
    }
    auto position = world.component_position(i);
    auto distance = fast_distance(difference(position, centre));
    if(distance < radius) {
      world.damage(i, wrap_word((int64_t(radius - distance) * overflow) / radius), attacker);
    }
  }
}
void direct_herc_damage(herc_health_state &h, damage_table const &table, herc_impact_context const &c,
                        size_t component, vec3<int32_t> const &position, projectile_ray const &ray,
                        random_state &random, herc_impact_world &world) {
  auto before = h.components.percent(table, component);
  auto share = wrap_word((ray.armour * ray.splash) >> 10);
  world.damage(component, wrap_word(ray.armour - share), ray.owner);
  if(share) {
    blast_herc(h, c, share, position, 500, ray.owner, random, world);
  }
  auto after = h.components.percent(table, component);
  size_t group = (before >> 5) == (after >> 5) ? 1 : 2;
  if(group == 2 && c.player && after < 100 && (component == 0 || component == 1)) {
    world.shake();
  }
  if(group == 2 && after != 256 && c.destructible_mounts && component >= 19 &&
     (random.next() & 4095) < (c.side == 0 ? 3 : 10) * 41) {
    world.destroy_mount(component);
    h.components.active.at(component) = 0;
    if(c.side == 1) {
      world.recover_mount(component, salvage_condition(wrap_word(fixed_multiply(500, after, 10))));
    }
    // This is the component core, bypassing the HERC entry's active gate. Clear
    // active before the finish-off so it cannot cascade into its parent part.
    struct no_cascade : damage_effects {
      void destroyed(size_t, bool &) override {
        throw std::runtime_error{"inactive mount unexpectedly cascaded"};
      }
    } effects;
    h.components.apply(table, component, 10000, random, effects);
  }
  if(world.effect_available()) {
    world.effect(ray.effects[group * 4 + (random.next() & 3)], position);
  }
  if(group == 2 && after != 256) {
    world.debris(2, position);
  }
}
auto hit_herc(herc_health_state &h, damage_table const &table, herc_impact_state &s,
              herc_impact_context const &c, projectile_ray const &ray, random_state &random,
              herc_impact_world &world)->int32_t {
  if(fast_distance(difference(h.position, ray.frame.translation)) > ray.length + ray.slack + c.radius) {
    return 0;
  }
  if(!c.player) {
    if((ray.shot_type == 0 || ray.shot_type == 1) && s.silence == 0) {
      h.radar = true;
    } else if(ray.shot_type == 2) {
      h.radar = false;
      s.silence = 6000;
    }
  }
  auto pose = rotation_transform(c.angles);
  pose.translation = h.position;
  auto relative = compose_transforms(pose, inverse_transform(ray.frame));
  auto remaining = ray.shield;
  auto distance = intersect_shield(h.shields, relative, ray.length, c.height, c.radius, remaining);
  if(!distance) {
    return 0;
  }
  s.rating_valid = false;
  s.damage_total = wrap_long(int64_t(s.damage_total) + ray.shield - remaining);
  auto effect = [&](size_t group, vec3<int32_t> const &position){
    if(world.effect_available()) {
      world.effect(ray.effects[group * 4 + (random.next() & 3)], position);
    }
  };
  if(!remaining) {
    effect(0, transform_point({0, distance, 0}, ray.frame));
    return distance;
  }
  if(c.player && !s.shields_down && int(h.shields.front) + h.shields.rear < 500) {
    world.message(21);
    s.shields_down = true;
  }
  auto hit = world.collision(ray);
  if(!hit) {
    return 0;
  }
  distance = hit->distance;
  s.damage_total = wrap_long(int64_t(s.damage_total) + ray.armour);
  auto position = transform_point({0, distance, 0}, ray.frame);
  direct_herc_damage(h, table, c, hit->component, position, ray, random, world);
  return distance;
}
} // namespace earthsiege2

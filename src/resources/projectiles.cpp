#include "projectiles.h"
#include <algorithm>
#include <stdexcept>
namespace earthsiege2 {
auto read_projectile_types(bytes source)->std::vector<projectile_type> {
  binary_reader f{source, "projectile table"};
  std::vector<projectile_type> result(f.integer<uint16_t>());
  for(auto &p : result) {
    for(auto *x : {&p.type, &p.subtype, &p.shield_damage, &p.armour_damage, &p.splash, &p.speed}) {
      *x = f.integer<int16_t>();
    }
    for(auto *a : {&p.shield_effects, &p.ground_effects, &p.armour_effects}) {
      for(auto &x : *a) {
        x = f.integer<int16_t>();
    }
      }
  }
  f.require_end();
  return result;
}
auto read_beam_types(bytes source)->std::vector<beam_type> {
  binary_reader f{source, "beam table"};
  std::vector<beam_type> result(f.integer<uint16_t>());
  for(auto &t : result) {
    for(auto *p : {&t.half_width, &t.colour, &t.frame}) {
      *p = f.integer<int16_t>();
  }
    }
  f.require_end();
  return result;
}
auto read_bullet_types(bytes source)->std::vector<bullet_type> {
  binary_reader f{source, "bullet table"};
  std::vector<bullet_type> result(f.integer<uint16_t>());
  for(auto &t : result) {
    for(auto *p :
        {&t.shape, &t.lifetime, &t.clip_radius, &t.interval, &t.fire_sound, &t.scatter, &t.lifetime_rate}) {
      *p = f.integer<int16_t>();
  }
    }
  f.require_end();
  return result;
}
auto read_rocket_types(bytes source)->std::vector<rocket_type> {
  binary_reader f{source, "rocket table"};
  std::vector<rocket_type> result(f.integer<uint16_t>());
  for(auto &t : result) {
    for(auto *p : {&t.shape, &t.lifetime, &t.acceleration, &t.slack, &t.interval, &t.sequence, &t.fire_sound}) {
      *p = f.integer<int16_t>();
  }
    }
  f.require_end();
  return result;
}
auto find_projectile(std::span<projectile_type const> types, int16_t kind, int16_t subtype)->int16_t {
  auto at =
      std::ranges::find_if(types, [&](auto const &p){ return p.type == kind && p.subtype == subtype; });
  if(at == types.end()) {
    throw std::runtime_error{"missing projectile subtype"};
  }
  return int16_t(at - types.begin());
}
} // namespace earthsiege2

#include "projectiles.h"
namespace earthsiege2 {
auto read_projectile_types(bytes source) -> std::vector<projectile_type> {
  binary_reader f{source, "projectile table"};
  std::vector<projectile_type> result(f.integer<uint16_t>());
  for(auto &p : result) {
    for(auto *x : {&p.type, &p.subtype, &p.shield_damage, &p.armour_damage, &p.splash, &p.speed})
      *x = f.integer<int16_t>();
    for(auto *a : {&p.shield_effects, &p.ground_effects, &p.armour_effects})
      for(auto &x : *a)
        x = f.integer<int16_t>();
  }
  f.require_end();
  return result;
}
} // namespace earthsiege2

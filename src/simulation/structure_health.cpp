#include "structure_health.h"
#include <algorithm>
#include <stdexcept>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto structure_uses_collision_sphere(structure_type const &t, bool dead, int16_t stages)->bool {
  return t.threads && (t.hulk == -1 || stages >= 2 || !dead);
}
auto structure_uses_collision_volume(structure_type const &t, bool dead, int16_t stages)->bool {
  return !structure_uses_collision_sphere(t, dead, stages) &&
         !(t.hulk == -1 && dead && t.components.size() <= 1);
}
structure_health::structure_health(structure_type const &type)
    : parts(type.components.size()),
      active(parts.size(), 1) {}
auto structure_health::fraction(structure_type const &type) const->int {
  int damage{0};
  int maximum{0};
  for(size_t i{0}; i < parts.size(); ++i) {
    damage += parts[i].damage;
    maximum += type.components[i].maximum_damage;
  }
  return maximum ? (damage << 8) / maximum : 0;
}
auto structure_health::every_part_gone(structure_type const &type) const->bool {
  for(size_t i{0}; i < parts.size(); ++i) {
    if(type.components[i].fire_shape >= 0 && parts[i].damage < type.components[i].maximum_damage) {
      return false;
    }
  }
  return true;
}
void damage_structure(structure_health &s, structure_type const &t, int16_t index, int16_t amount, int owner,
                      random_state &random, structure_effects &effects) {
  if(t.invulnerable) {
    return;
  }
  index = std::max<int16_t>(index, 0);
  if(!s.active.at(index)) {
    return;
  }
  auto &part{s.parts.at(index)};
  auto const &type{t.components.at(index)};
  int taken = int(part.damage) + amount;
  bool destroyed = taken >= type.maximum_damage;
  if(!destroyed && taken > type.maximum_damage / 2) {
    int tenth = (10 << 16) / type.maximum_damage;
    for(int i = fixed_multiply(part.damage, tenth, 16), end = fixed_multiply(taken, tenth, 16); i < end; ++i) {
      if((random.next() & 4095) < 410) {
        destroyed = true;
        break;
      }
    }
  }
  if(!destroyed) {
    part.damage = wrap_word(taken);
    return;
  }
  part.owner = owner;
  part.damage = type.maximum_damage;
  s.active[index] = 0;
  if(s.fraction(t) == 256) {
    bool was_dead = s.dead;
    s.dead = true;
    s.radar = false;
    effects.neutralised(owner, was_dead);
  }
  if(type.death_effect != -1) {
    std::array<int16_t, 4> constexpr stages{8, 6, 6, 2};
    part.stages = stages.at(type.death_effect);
    part.timer = 300;
  }
}
void tick_structure(structure_health &s, structure_type const &t, std::span<uint16_t> cells,
                    std::span<uint16_t const> counts, vec3<int16_t> const &angles, int16_t delta, int detail,
                    random_state &random, structure_effects &effects, bool idle) {
  auto dependents{[&](this auto const &self, size_t index)->void {
    for(size_t j{0}; j < s.parts.size(); ++j) {
      if(t.components[j].parent == int(index) && s.parts[j].damage < t.components[j].maximum_damage) {
        damage_structure(s, t, j, t.components[j].maximum_damage, s.parts[index].owner, random, effects);
        self(j);
      }
    }
  }};
  auto frame = rotation_transform(angles);
  frame.translation = s.position;
  for(size_t i{0}; i < s.parts.size(); ++i) {
    auto &part{s.parts[i]};
    auto const &type{t.components[i]};
    if(!part.stages) {
      continue;
    }
    part.timer = countdown(part.timer, delta);
    if(part.timer) {
      continue;
    }
    auto stage = --part.stages;
    if(!stage) {
      if(t.hulk == -1 && type.cell_sequence == -1 && s.parts.size() == 1) {
        s.hidden = true;
        s.position[2] = -100000;
        frame.translation = s.position;
      } else if(type.fire_shape >= 0) {
        bool whole = t.fire_shape >= 0;
        if(!whole || s.every_part_gone(t)) {
          effects.fire(whole ? t.fire_shape : type.fire_shape, whole ? t.fire_point : type.fire_point);
        }
      }
    } else if(stage == 1) {
      bool gone = s.every_part_gone(t);
      bool whole = t.fire_shape >= 0 && type.fire_shape >= 0 && gone;
      auto sequence = whole ? t.death_effect : type.death_effect;
      auto local = whole ? t.fire_point : type.fire_point;
      if(sequence >= 0) {
        std::array<int16_t, 4> constexpr explosions{16, 21, 15, 15};
        if(effects.effect_available()) {
          effects.explosion(explosions.at(sequence),
                            sequence ? transform_point(vector_cast<int32_t>(local), frame) : s.position);
        }
        part.timer = sequence ? 0 : 2000;
      }
      effects.debris(i);
      if(gone && t.hulk >= 0) {
        s.hulk = true;
      } else if(type.cell_sequence >= 0) {
        cells[size_t(type.cell_sequence)] = 1;
        dependents(i);
      }
    } else {
      if(detail == 2 || (detail == 1 && (stage & 1))) {
        vec3<int32_t> local;
        for(size_t j{0}; j < 3; ++j) {
          int spread = type.smoke_spread[j];
          if(!spread) {
            throw std::runtime_error{"zero structure smoke spread"};
          }
          local[j] = wrap_word((random.next() & 32767) % (spread * 2)) - spread + type.position[j];
        }
        if(effects.effect_available()) {
          effects.explosion(15, transform_point(local, frame));
        }
        part.timer = 300;
      }
      if(stage == 4) {
        dependents(i);
      }
    }
  }
  if(s.dead || !idle) {
    return;
  }
  if(t.cell_sequence >= 0) {
    s.timer = countdown(s.timer, delta);
    if(!s.timer) {
      s.timer = t.cell_interval;
      auto i = size_t(t.cell_sequence);
      cells[i] = (cells[i] + 1) % counts[i];
    }
  }
  if(t.threads) {
    effects.pose(100);
  }
}
} // namespace earthsiege2

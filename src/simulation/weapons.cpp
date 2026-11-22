#include "weapons.h"
#include <algorithm>
#include <stdexcept>
#include "fixed_math.h"
namespace earthsiege2 {
auto ammunition_weapon(int16_t id)->bool {
  switch(id) {
  case 1:
  case 2:
  case 3:
  case 4:
  case 5:
  case 13:
  case 14:
  case 15:
  case 16:
  case 21:
  case 26:
    return true;
  default:
    return false;
  }
}
auto equipment_pod(int16_t id)->bool {
  return id == 18 || id == 29 || id == 30 || id == 31 || id == 32;
}
auto make_weapon(int16_t id, int16_t subtype, std::span<weapon_template const> types,
                 std::span<projectile_type const> projectiles)->weapon_state {
  weapon_state s;
  s.id = id;
  s.subtype = subtype;
  if(id == 0 || id == 27) {
    s.model_present = false;
    return s;
  }
  if(id < 0 || size_t(id) >= types.size()) {
    throw std::runtime_error{"weapon id outside templates"};
  }
  auto const &t{types[id]};
  if(equipment_pod(id)) {
    if(id == 31) {
      s.charge = 2000;
    }
    return s;
  }
  s.projectile = t.projectile;
  if(s.projectile == 34) {
    auto at = std::ranges::find_if(
        projectiles, [&](auto const &p){return p.type == 0 && p.subtype == (subtype == 5 ? 0 : subtype);});
    if(at == projectiles.end()) {
      throw std::runtime_error{"missing missile subtype"};
    }
    s.projectile = int16_t(at - projectiles.begin());
  }
  if(s.projectile < 0 || size_t(s.projectile) >= projectiles.size()) {
    throw std::runtime_error{"projectile id outside table"};
  }
  if(ammunition_weapon(id)) {
    s.rounds = t.magazine;
    s.remaining_ammo = int32_t(t.magazine) * 256;
  }
  return s;
}
void push_energy_gauge(weapon_state &w) {
  if(!w.id || w.id == 27 || ammunition_weapon(w.id) || equipment_pod(w.id)) {
    return;
  }
  if(w.power_changed) {
    w.gauge_position = int(w.target) * 1024 / 1200;
  } else {
    w.target = wrap_word(w.gauge_position * 1200 >> 10);
  }
}
void push_ammo_gauge(weapon_state &w, int16_t delta) {
  if(!ammunition_weapon(w.id)) {
    return;
  }
  // WeaponMount_PushAmmoGaugeState (0040f330): the display count follows
  // the magazine in 256ths, once per player cockpit exchange.
  int32_t rounds = int32_t(w.rounds) * 256;
  if(w.remaining_ammo > rounds) {
    w.remaining_ammo -= integrate(250, delta);
  }
  w.remaining_ammo = std::max(w.remaining_ammo, rounds);
}
void adjust_weapon_power(weapon_state &w, int change) {
  if(!w.id || w.id == 27 || ammunition_weapon(w.id) || equipment_pod(w.id)) {
    return;
  }
  w.target = std::clamp<int>(int(w.target) + change, 0, 1200);
  w.power_changed = w.next_power_changed = true;
}
auto charge_turbo(weapon_state &w, int16_t budget)->int16_t {
  if(w.turbo_engaged) {
    w.charge = wrap_word(w.charge - 35);
    if(w.charge < 1) {
      w.charge = 0;
      w.turbo_engaged = false;
    }
  }
  int16_t used{0};
  if(!w.destroyed) {
    auto deficit = wrap_word(2000 - w.charge);
    if(deficit > 0) {
      used = std::min({int16_t(20), budget, deficit});
      w.charge = wrap_word(w.charge + used);
    }
  }
  return wrap_word(budget - used);
}
auto weapon_spent(weapon_state const &s)->bool {
  return !s.id || s.id == 27 || equipment_pod(s.id) || s.destroyed || (ammunition_weapon(s.id) && !s.rounds);
}
auto weapon_ready(weapon_state const &s, weapon_template const &t)->bool {
  if(!s.id || s.id == 27 || equipment_pod(s.id) || s.destroyed) {
    return false;
  }
  if(ammunition_weapon(s.id)) {
    return !s.refire && s.rounds;
  }
  if(s.id == 6 || s.id == 22) {
    return s.charge >= std::max(t.energy_low, s.target) || (s.recent && s.charge >= t.shot_cost);
  }
  return !s.refire &&
         s.charge >= (t.energy_low < t.shot_cost ? std::max(t.energy_low, s.target) : t.shot_cost);
}
auto weapon_in_range(weapon_template const &t, int32_t distance)->bool {
  return t.minimum_range < distance && distance < t.range;
}
auto ammunition_kind(weapon_state const &s, std::span<projectile_type const> types)->int16_t {
  if(ammunition_weapon(s.id) && s.projectile >= 0 && size_t(s.projectile) < types.size() &&
     types[s.projectile].type == 0) {
    return types[s.projectile].subtype;
  }
  return 5;
}
auto charge_weapon(weapon_state &s, int16_t pool, bool drain, int16_t delta)->int16_t {
  int32_t used{0};
  if(!s.destroyed) {
    s.refire = countdown(s.refire, delta);
    s.recent = s.recent && s.next_recent;
    auto difference = wrap_word((drain ? 0 : s.target) - s.charge);
    if(s.id == 25) {
      difference = wrap_word(2 * difference);
    }
    used = difference > 0 ? std::min({int32_t(difference), s.rate, int32_t(pool)})
                          : std::max(int(difference), -5);
    s.charge = wrap_word(s.charge + used - (s.id == 25 ? used >> 1 : 0));
  }
  return wrap_word(pool - used);
}
auto choose_weapon(std::span<weapon_state const> weapons, std::span<weapon_template const> types,
                   std::span<projectile_type const> projectiles, weapon_choice_context &c,
                   random_state &random)->weapon_choice {
  int floor = 150 - ((int(c.fear) * 250 + 1023) >> 10);
  bool all_spent{true};
  weapon_choice result;
  auto shield = c.target_kind == 0 ? c.front_shield : 0;
  for(size_t i{0}; i < weapons.size(); ++i) {
    auto const &s{weapons[i]};
    if(weapon_spent(s)) {
      continue;
    }
    all_spent = false;
    auto const &t{types[s.id]};
    auto const &p{projectiles[s.projectile]};
    auto ammo = ammunition_kind(s, projectiles);
    bool range = weapon_in_range(t, c.range);
    if(ammo == 0 && range && !c.radar && !c.silence) {
      c.radar = true;
    }
    if(!range || (ammo != 3 && ammo != 5 && !c.locks.at(ammo)) || !weapon_ready(s, t)) {
      continue;
    }
    auto damage = shield == 0 ? p.armour_damage
                  : shield < p.shield_damage ? p.armour_damage + 10000
                                             : p.shield_damage;
    int score = ((100 * damage) >> 10) - ((1000 * int(t.ai_shot_cost)) >> 10);
    auto jitter = c.target_kind == 0 ? 35 : 30;
    auto first = (random.next() & 32767) % jitter;
    auto second = (random.next() & 32767) % jitter;
    score += first * second;
    result.scores.push_back({i, score});
    if(score > floor) {
      result.slot = i;
      floor = wrap_word(score);
    }
  }
  if(all_spent) {
    c.poll = std::max<int16_t>(c.poll, 1000);
  }
  c.unarmed = all_spent;
  return result;
}
auto weapon_condition(weapon_state &s, projectile_type const *p, int16_t before, int16_t after,
                      random_state &random, std::function<void()> const &on_destroy)->bool {
  bool changed{false};
  auto destroy{[&]{
    if(!s.destroyed) {
      s.destroyed = true;
      s.model_present = false;
      changed = true;
      if(on_destroy) {
        on_destroy();
      }
    }
  }};
  if(after == 256) {
    destroy();
  }
  if(s.id == 29) {
    s.cached_damage = after;
  } else if(!ammunition_weapon(s.id) && !equipment_pod(s.id)) {
    s.rate = 20;
    if(after > 128) {
      s.rate -= fixed_multiply(20, ((after - 128) / 25) * 100, 10);
    }
  } else if(ammunition_weapon(s.id) && s.rounds && after > 128 && p) {
    if(p->type == 0) {
      auto stop = (after - 128) / 25;
      auto start = std::max(-1, (before - 128) / 25);
      for(int i{0}; i < std::max(0, stop - start); ++i) {
        if((random.next() & 1023) < 300) {
          destroy();
          break;
        }
      }
    } else if(p->type == 2) {
      s.refire_scale = wrap_word(1024 - ((after - 128) / 25) * 102);
    }
  }
  return changed;
}
} // namespace earthsiege2

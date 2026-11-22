#include "herc_health.h"
#include <algorithm>
#include "fixed_math.h"
namespace earthsiege2 {
void fit_weapon_damage(damage_table &t, int16_t slot, weapon_template const &weapon) {
  if(slot < 0) {
    throw std::runtime_error{"negative damage mount slot"};
  }
  auto &piece{t.pieces.at(19 + slot)};
  auto parent = piece.parent;
  piece = weapon.damage;
  piece.parent = parent;
  for(auto &d : piece.dependents) {
    d[1] = wrap_word(12 + slot);
  }
  t.internals.at(12 + slot) = weapon.internal_max;
}
void update_shield_capacity(herc_health_state &h, damage_table const &t, chassis_profile const &p,
                            herc_damage_context const &c) {
  auto d = h.components.internal_percent(t, 4);
  auto capacity = p.field(190);
  int value = d < 128 ? capacity : fixed_multiply(capacity, 1024 - 102 * ((d - 128) / 25), 10);
  if(c.shield_pod) {
    auto slot = c.mounts.at(*c.shield_pod);
    if(slot >= 0) {
      d = h.components.percent(t, 19 + slot);
      if(d < 225) {
        value += fixed_multiply(1024 - 204 * (d / 51), capacity, 10);
      }
    }
  }
  h.shields.capacity = wrap_word(value);
}
void damage_herc(herc_health_state &h, damage_table const &t, chassis_profile const &p,
                 herc_damage_context const &c, size_t index, int16_t amount, int attacker,
                 random_state &random, herc_damage_effects &e) {
  if((c.player && c.invulnerable) || !h.components.active.at(index)) {
    return;
  }
  auto set_state{[&](herc_state state){
    h.state = state;
    e.install(state);
  }};
  auto release{[&]{
    if(h.target != -1) {
      auto target = h.target;
      h.target = -1;
      h.changed = true;
      e.release_target(target);
    }
  }};
  std::vector<int16_t> old(c.mounts.size());
  for(size_t i{0}; i < c.mounts.size(); ++i) {
    if(c.mounts[i] >= 0) {
      old[i] = h.components.percent(t, 19 + c.mounts[i]);
    }
  }
  auto old_shield = c.player ? h.components.internal_percent(t, 4) : 0;
  h.components.apply(t, index, amount, random, e);
  if(c.player) {
    auto now = h.components.internal_percent(t, 4);
    if(old_shield < 256 && now == 256) {
      e.message(12);
    } else if(old_shield == 0 && now != 0) {
      e.message(3);
    }
  }
  for(size_t i{0}; i < c.mounts.size(); ++i) {
    if(c.mounts[i] < 0) {
      continue;
    }
    auto now = h.components.percent(t, 19 + c.mounts[i]);
    e.weapon(i, old[i], now);
    if(c.player && old[i] != 256 && now == 256) {
      e.message(16);
    }
  }
  update_shield_capacity(h, t, p, c);
  auto leg_count = p.field(72);
  bool flyer = p.field(78) != 0;
  if(!flyer) {
    std::vector<int16_t> legs;
    std::array<int, 4> constexpr internal{0, 1, 10, 11};
    for(int i{0}; i < leg_count; ++i) {
      auto d = h.components.internal_percent(t, internal.at(i));
      legs.push_back(d);
      if(d == 256 && size_t(i) < h.shadows.size() && h.shadows[i]) {
        e.remove_shadow(i);
        h.shadows[i] = false;
      }
    }
    if(!h.immobile && leg_count) {
      int left = legs.at(0);
      int right = legs.at(1);
      if(leg_count == 4) {
        left = (left + legs[2]) >> 1;
        right = (right + legs[3]) >> 1;
      }
      if(std::ranges::count(legs, 256) >= leg_count / 2) {
        if(!h.destroyed) {
          if(attacker != -1) {
            e.credit(attacker, false, false);
            if(c.attacker_player && c.selected) {
              e.message(47);
            }
          }
          e.report(false);
          if(c.action) {
            e.action();
          }
          set_state(herc_state::disabled);
        }
        h.immobile = true;
        release();
      } else if(std::max(left, right) > 140) {
        if(c.player && !h.structural) {
          e.message(19);
        }
        h.structural = true;
      } else if(std::max(left, right) > 80) {
        if(c.player && !h.leg_damage) {
          e.message(8);
        }
        h.leg_damage = true;
      }
    }
  }
  if(!h.destroyed &&
     (h.components.fully_destroyed(t, 0) || h.components.fully_destroyed(t, 1) ||
      h.components.internal_percent(t, 9) == 256 || h.components.internal_percent(t, 8) == 256)) {
    h.destroyed = true;
    bool stopped = h.immobile;
    damage_herc(h, t, p, c, 0, 30000, -1, random, e);
    if(attacker != -1) {
      e.credit(attacker, stopped, true);
    }
    if(!stopped) {
      e.report(true);
      if(c.action) {
        e.action();
      }
    }
    release();
    h.radar = false;
    if(attacker != -1 && c.attacker_player && c.selected) {
      e.message(46);
    }
    if(p.field(74)) {
      h.hidden = true;
      h.position[2] = -100000;
      set_state(herc_state::in_limbo);
      for(int i{0}; i < h.shadow_count; ++i) {
        if(h.shadows.at(i)) {
          e.remove_shadow(i);
          h.shadows[i] = false;
        }
      }
      h.shadow_count = 0;
    } else if(!flyer) {
      set_state(herc_state::dead);
    }
  }
  if(!h.engine_damage && !h.engine_critical) {
    auto d = h.components.internal_percent(t, 5);
    if(d > 192) {
      if(c.player) {
        e.message(4);
      }
      h.engine_critical = true;
    } else if(d > 128) {
      if(c.player) {
        e.message(4);
      }
      h.engine_damage = true;
    }
  }
  e.pump();
}
} // namespace earthsiege2

#include "systems.h"
#include <algorithm>
#include "fixed_math.h"
namespace earthsiege2 {
auto arbitrate_power(std::span<weapon_state> mounts, int16_t budget, int16_t selected, bool player,
                     bool unlimited, int16_t delta, weapon_tick_hooks *hooks)->int16_t {
  std::vector<size_t> pending;
  for(size_t i = 0; i < mounts.size(); ++i) {
    if(mounts[i].id && mounts[i].id != 27) {
      pending.push_back(i);
  }
    }
  auto before = budget;
  bool drain{};
  while(!pending.empty()) {
    auto at = std::ranges::find(pending, size_t(selected));
    if(at == pending.end()) {
      at = std::ranges::max_element(pending, {}, [&](size_t i){
        auto const &m = mounts[i];
        return !ammunition_weapon(m.id) && !equipment_pod(m.id) ? m.charging ? 10000 : int(m.target) : 0;
      });
    }
    auto i = *at;
    pending.erase(at);
    auto &m = mounts[i];
    if(hooks) {
      hooks->begin(i, m, delta);
    }
    if(!m.destroyed) {
      m.power_changed = m.power_changed && m.next_power_changed;
      m.next_power_changed = false;
    }
    if(!ammunition_weapon(m.id) && !equipment_pod(m.id)) {
      auto diff = (drain ? 0 : m.target) - m.charge;
      budget = charge_weapon(m, budget, drain, delta);
      if(!m.destroyed && diff <= 0) {
        m.charging = false;
      }
    } else {
      if(m.id == 31) {
        budget = charge_turbo(m, budget);
      }
      if(!m.destroyed) {
        m.refire = countdown(m.refire, delta);
        m.recent = m.recent && m.next_recent;
      }
    }
    if(!m.destroyed) {
      m.next_recent = false;
    }
    if(hooks) {
      hooks->end(i, m);
    }
    drain = drain || m.charging;
  }
  return player && unlimited ? before : budget;
}
void tick_power_and_locks(std::span<weapon_state> mounts, std::span<projectile_type const> projectiles,
                          systems_state &s, systems_context const &c, combatant const &a,
                          combatant const *target, int16_t delta, int32_t clock, random_state &random,
                          systems_world &world, weapon_tick_hooks *hooks) {
  auto pool = wrap_word(s.pool + integrate(s.reactor, delta));
  auto budget = arbitrate_power(mounts, wrap_word(pool - 500), c.player ? s.selected : -1, c.player,
                                c.unlimited, delta, hooks);
  budget = recharge_shields(s.shield, budget);
  s.pool = std::clamp<int16_t>(wrap_word(budget + 500), 0, 10000);
  s.own_jammer = c.own_jammer_pod && (c.player ? c.own_jammer_button : c.active);
  s.locks.fill(false);
  s.lamp = false;
  if(!target) {
    return;
  }
  auto const &b = *target;
  bool spoof_now{};
  if(b.kind == combat_kind::herc && c.target_jammer) {
    s.ecm_timer = countdown(s.ecm_timer, delta);
    if(!s.ecm_timer) {
      auto weight = c.targeting_damage && *c.targeting_damage < 51 ? 5 : 20;
      s.spoofed = (random.next() & 4095) < weight * 41;
      spoof_now = s.spoofed;
      s.ecm_timer = s.spoofed ? 5000 : 1500;
    }
  } else {
    s.spoofed = false;
  }
  auto delay = c.flyer ? int16_t(0) : wrap_word(std::min(combat_distance(a, b) >> 2, 32767));
  auto error = wrap_word(point_bearing(b.position, a.position) - a.heading + (c.flyer ? 0 : a.twist));
  bool los = a.side == 0 ? world.line_of_sight(a.id, b.id) : world.line_of_sight(b.id, a.id);
  bool hold = s.changed || error < -12288 || error >= 12288 || !los;
  if(hold) {
    std::fill_n(s.timers.begin(), 3, delay);
  } else {
    std::array<int16_t, 5> rounds{};
    for(auto const &m : mounts) {
      if(ammunition_weapon(m.id)) {
        auto kind = ammunition_kind(m, projectiles);
        if(kind != 5) {
          rounds.at(kind) = wrap_word(rounds.at(kind) + m.rounds);
        }
      }
    }
    for(auto kind : {0, 4, 1, 2}) {
      if(!rounds[kind]) {
        continue;
      }
      bool reset = kind == 0 || kind == 4 ? !c.active || spoof_now
                   : kind == 1            ? spoof_now
                                          : !(c.target_active || c.target_jammer);
      if(reset) {
        s.timers[kind] = delay;
      } else {
        s.timers[kind] = countdown(s.timers[kind], delta);
        s.locks[kind] = !s.timers[kind] && (kind == 2 || !s.spoofed);
      }
    }
  }
  if(c.player) {
    auto kind = s.selected >= 0 ? ammunition_kind(mounts[size_t(s.selected)], projectiles) : 5;
    s.lamp = kind == 5 ? std::ranges::any_of(s.locks, [](bool v){ return v; }) : s.locks.at(kind);
    if(s.lamp) {
      s.tone_seen = true;
      if(clock & 64) {
        if(!s.tone_phase) {
          world.tone(21);
          s.tone_phase = true;
        }
      } else {
        s.tone_phase = false;
      }
    } else if(s.tone_seen) {
      world.tone(22);
      s.tone_seen = false;
    } else if(s.changed) {
      world.tone(20);
    }
  }
  if(hold) {
    s.changed = false;
  }
}
} // namespace earthsiege2

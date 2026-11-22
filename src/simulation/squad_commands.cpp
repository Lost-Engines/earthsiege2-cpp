#include "squad_commands.h"
#include <limits>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
namespace {
auto range(vec3<int32_t> const &a, vec3<int32_t> const &b)->int32_t {
  return fast_distance(
      {wrap_long(int64_t(a[0]) - b[0]), wrap_long(int64_t(a[1]) - b[1]), wrap_long(int64_t(a[2]) - b[2])});
}
auto out(combatant const &u)->bool {
  return u.destroyed || u.immobile || u.unarmed;
}
auto mask(herc_policy_state const &p)->uint16_t {
  return p.brain.index < 0 ? 0 : descriptor(p.brain.family, p.brain.index).mask;
}
} // anonymous namespace
auto receive_squad_command(size_t id, squad_command const &order, int prior, squad_command_world &w)->bool {
  auto &u{w.unit(id)};
  auto &p{w.policy(id)};
  auto &s{w.squad_state(id)};
  int selected = w.player_selection();
  int said{-1};
  bool accepted{false};
  auto engage{[&](int target){
    p.standing = 4;
    p.standing_target = target;
    auto flags = mask(w.policy(target));
    s.required_tier = flags & 32 ? 2 : flags & 16 ? 1 : 0;
    w.ordered(id, target);
    p.accumulated = 0;
    accepted = true;
  }};
  auto neutralised{[&](int target){
    return target < 0 || w.unit(target).destroyed || w.unit(target).immobile;
  }};
  switch(order.verb) {
  case 0:
    u.courtesy = false;
    if(out(u)) {
      said = 0x1b;
    } else if(mask(p) & 16) {
      said = 0xd;
    } else if(neutralised(selected)) {
      said = 0x12;
    } else if(p.standing == 4 && p.standing_target == selected) {
      said = 0xf;
    } else {
      engage(selected);
      said = 0x11;
    }
    break;
  case 1:
    if(out(u)) {
      said = 0x1e;
    } else if(selected < 0) {
      said = 0x12;
    } else {
      if(p.standing == 4 && p.standing_target == selected) {
        p.standing = 0;
      }
      if(u.courtesy) {
        said = 0xf;
      } else {
        said = 0x16;
        accepted = true;
        u.courtesy = true;
        if((mask(p) & 2) && u.target == selected) {
          if(mask(p) & 4) {
            p.brain.countdown = 0;
          } else if(int next = w.acquire(id, 1, 0); next >= 0) {
            w.ordered(id, next);
          } else {
            w.initial(id);
          }
        }
      }
    }
    break;
  case 2:
    {
    if(out(u)) {
      said = 0x1b;
      break;
    }
    int threat{-1};
    int nearest = 60000;
    for(auto candidate : w.actors()) {
      auto const &other{w.unit(candidate)};
      if(other.kind != combat_kind::herc || out(other) || other.target != int(order.issuer)) {
        continue;
      }
      int distance = range(w.unit(order.issuer).position, other.position);
      if(distance < nearest) {
        nearest = distance;
        threat = int(candidate);
      }
    }
    if(threat < 0) {
      said = 0x1d;
    } else if(u.target == threat && (mask(p) & 2)) {
      said = 0x1a;
    } else {
      engage(threat);
      said = 0xb;
    }
    break;
  }
  case 3:
  case 10:
  case 15:
    if(u.immobile) {
      said = 0x1b;
    } else {
      auto members = w.members(id);
      said = range(u.position, w.unit(members.front()).position) < 25000 ? 0x1e : 0x14;
      w.install(id, herc_state::patrolling);
      p.standing = 0;
      p.accumulated = 0;
      accepted = true;
    }
    break;
  case 4:
  case 16:
    said = p.radar_enabled ? 0xf : 0x26;
    p.radar_enabled = true;
    p.force_radar = true;
    accepted = true;
    break;
  case 7:
  case 17:
    said = 0x28;
    p.radar_enabled = false;
    p.force_radar = false;
    accepted = true;
    break;
  case 5:
    u.courtesy = false;
    if(out(u)) {
      said = 0x1b;
    } else {
      said = (mask(p) & 2) ? 0x20 : 0x1c;
      accepted = true;
      if(!(mask(p) & 2)) {
        int next = w.acquire(id, 1, 0);
        if(next >= 0) {
          bool hold{false};
          if(u.order_verb == 2) {
            int post = w.guarded_unit(id);
            hold = post >= 0 && range(u.position, w.unit(post).position) < 100000;
          }
          p.standing = 0;
          if(hold) {
            w.initial(id);
          } else {
            w.ordered(id, next);
          }
        }
      }
      s.fire_at_will = true;
    }
    break;
  case 8:
    if(mask(p) & 2) {
      w.initial(id);
      p.standing = 0;
    }
    said = 0xc;
    accepted = true;
    s.fire_at_will = false;
    p.accumulated = 0;
    break;
  case 11:
    u.courtesy = false;
    if(out(u)) {
      said = 0x1b;
    } else if(p.standing == 4 && p.standing_target == order.subject) {
      said = 0xf;
    } else if(neutralised(order.subject)) {
      said = 0x1d;
    } else {
      engage(order.subject);
      said = 0x11;
    }
    break;
  case 12:
    {
    bool same = s.guard_target >= 0 && order.subject >= 0
                    ? s.guard_target == order.subject
                    : s.guard_target < 0 && order.subject < 0 &&
                          fast_distance_2d(wrap_long(int64_t(s.destination[0]) - order.point[0]),
                                           wrap_long(int64_t(s.destination[1]) - order.point[1])) < 1000;
    if(out(u)) {
      said = 0x1b;
    } else if(p.standing == 6 && same) {
      said = 0x20;
    } else {
      w.install(id, herc_state::guarding);
      p.standing = 6;
      said = 0x17;
      accepted = true;
    }
    s.destination = {order.point[0], order.point[1], 0};
    s.guard_target = order.subject;
    break;
  }
  case 13:
  case 14:
    {
    int verb = order.verb == 13 ? 2 : 1;
    if(u.immobile) {
      said = 0x1b;
    } else if(p.standing == verb && range(u.position, order.point) < 2000) {
      said = 0x20;
    } else {
      w.install(id, herc_state::patrolling);
      p.standing = int16_t(verb);
      said = 0x2a;
      accepted = true;
    }
    s.destination = {order.point[0], order.point[1], 0};
    break;
  }
  }
  if(prior == 0 || (prior == 1 && accepted)) {
    w.message(id, said);
  }
  return accepted;
}
auto broadcast_squad_command(std::span<size_t const> members, squad_command const &order,
                             squad_command_world &w, std::function<bool(size_t, int)> const &receive)
->bool {
  std::vector<bool> told(members.size());
  int prior{0};
  for(;;) {
    int best{-1};
    int best_score{-1};
    int best_range = std::numeric_limits<int>::max();
    for(size_t slot{0}; slot < members.size(); ++slot) {
      auto id = members[slot];
      auto const &u{w.unit(id)};
      auto const &p{w.policy(id)};
      if(told[slot] || id == order.issuer || u.destroyed) {
        continue;
      }
      int score{0};                                                            // JOIN ON ME leaves this stack word uninitialised in the original.
      switch(order.verb) {
      case 0:
      case 2:
      case 5:
        score = !(mask(p) & 2);
        break;
      case 1:
      case 8:
      case 15:
        score = bool(mask(p) & 2);
        break;
      case 4:
        score = !p.radar_enabled;
        break;
      case 7:
        score = p.radar_enabled;
        break;
      }
      if(score < best_score) {
        continue;
      }
      int distance = range(u.position, w.unit(order.issuer).position);
      if(distance < best_range || score > best_score) {
        best = int(slot);
        best_score = score;
        best_range = distance;
      }
    }
    if(best < 0) {
      break;
    }
    if(receive(members[best], prior)) {
      prior = 2;
    } else if(!prior) {
      prior = 1;
    }
    told[best] = true;
    if((order.verb == 0 || order.verb == 2) && prior == 2) {
      break;
    }
  }
  return prior == 2;
}
} // namespace earthsiege2

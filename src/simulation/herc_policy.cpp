#include "herc_policy.h"
#include <algorithm>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
namespace {
auto out(combatant const &a)->bool {
  return a.unarmed || a.immobile || a.destroyed;
}
auto mask(herc_policy_state const &s)->uint16_t {
  return s.brain.index < 0 ? 0 : descriptor(s.brain.family, s.brain.index).mask;
}
} // anonymous namespace
auto herc_fear(policy_health const &h)->int16_t {
  if(!h.components || !h.table) {
    return 0;
  }
  auto score = h.components->overall_percent(*h.table);
  for(auto [limit, penalty] : std::array{std::pair{60, 5}, std::pair{120, 25}, std::pair{180, 50}}) {
    int count{0};
    for(auto i : {0, 1, 4, 5, 6, 7}) {
      count += h.components->internal_percent(*h.table, i) > limit;
    }
    if(!count) {
      break;
    }
    score = wrap_word(score + count * penalty);
  }
  return score;
}
auto check_retreat(size_t id, herc_policy_world &world)->bool {
  auto &a{world.unit(id)};
  auto &s{world.policy(id)};
  if(out(a)) {
    bool harmless = a.target >= 0 &&
                    (world.unit(a.target).kind == combat_kind::structure ||
                     world.unit(a.target).kind == combat_kind::other) &&
                    !world.health(a.target).armament;
    if(harmless) {
      world.initial(id);
    } else {
      world.install(id, herc_state::fleeing);
    }
    return true;
  }
  auto fear = herc_fear(world.health(id));
  int32_t total{0};
  for(auto other : world.actors()) {
    auto const &b{world.unit(other)};
    if(b.kind == combat_kind::herc && b.target == int(id)) {
      total = wrap_long(int64_t(total) + b.rating);
    }
  }
  bool flee{false};
  if(fear > 70) {
    s.fear = 1000;
    flee = a.holders != 0;
  } else if(fear > 50) {
    s.fear = 600;
    flee = a.holders > 2 || (a.holders != 0 && total > a.rating);
  } else if(fear > 30) {
    s.fear = 300;
    flee = a.holders > 2 && total / a.holders > a.rating;
  }
  if(flee) {
    world.install(id, herc_state::fleeing);
  }
  return flee;
}
void select_aim_component(size_t id, random_state &random, herc_policy_world &world) {
  auto &s{world.policy(id)};
  auto const &a{world.unit(id)};
  s.aim_component = -1;
  if(a.target < 0) {
    return;
  }
  auto roll = random.next() & 127;
  auto h = world.health(id);
  auto target = world.health(a.target);
  int begin{0};
  int end{7};
  if(world.unit(a.target).collapsed) {
    end = 1;
  } else if(roll < 40 || (h.targeting_damage && *h.targeting_damage < 170)) {
    begin = 7;
    end = 19;
  } else if(roll < 80) {
    begin = 19;
    end = 19 + h.weapon_count;
  }
  int best{0};
  for(int i = begin; i < end; ++i) {
    if(target.components && !target.components->active.at(i)) {
      continue;
    }
    // The original reads its own damage and mount count, not the target's.
    auto score = wrap_word((h.components ? h.components->percent(*h.table, i) : 0) + (random.next() & 63));
    if(score > best) {
      best = score;
      s.aim_component = int16_t(i);
    }
  }
}
void reassess_herc(size_t id, random_state &random, herc_policy_world &world) {
  auto &s{world.policy(id)};
  auto &a{world.unit(id)};
  auto members = world.members(id);
  bool player_led = !members.empty() && world.unit(members.front()).player;
  if(player_led && !s.force_radar) {
    s.radar_enabled = false;
  } else if(!s.radar_silence) {
    s.radar_enabled = true;
  }
  if(s.keep_target) {
    s.keep_target = false;
  } else if(s.standing >= 0 && s.standing <= 2) {
    bool movement = s.standing == 1 || (!s.standing && (a.order_verb == 5 || a.order_verb == 6));
    if(movement && (mask(s) & 2)) {
      world.initial(id);
      return;
    }
    world.select(id, world.acquire(id, 1, 0));
    if(a.target < 0) {
      world.initial(id);
      return;
    }
  } else {
    world.select(id, s.standing_target);
    if(a.target < 0 || world.unit(a.target).destroyed) {
      world.select(id, world.acquire(id, 0, 0));
      if(a.target < 0) {
        world.initial(id);
        return;
      }
    }
  }
  if(!members.empty() && members.front() == id) {
    for(auto other : members.subspan(1)) {
      auto const &b{world.unit(other)};
      if(b.kind == combat_kind::herc && !b.immobile && !b.destroyed && !(mask(world.policy(other)) & 2)) {
        world.reassess(other);
      }
    }
  }
  s.aim_component = -1;
  if(check_retreat(id, world) || a.target < 0) {
    return;
  }
  auto const &b{world.unit(a.target)};
  if(b.kind == combat_kind::structure || b.kind == combat_kind::other) {
    world.install(id, herc_state::attacking_base);
  } else if(b.kind == combat_kind::aircraft) {
    world.install(id, herc_state::attacking_flyer);
  } else {
    auto rating = relative_rating(a, b, random);
    auto h = world.health(id);
    auto state = rating == 1 ? herc_state::attacking
                 : rating == 2 && !h.legs_damaged && !h.legs_crippled && h.mobility > 185
                     ? herc_state::flanking
                     : herc_state::facing_off;
    world.install(id, state);
    select_aim_component(id, random, world);
  }
}
void react_to_fire(size_t id, int attacker, int16_t damage, int player, random_state &random,
                   herc_policy_world &world) {
  auto &s{world.policy(id)};
  if(s.brain.index < 0) {
    return;
  }
  auto &a{world.unit(id)};
  auto const &b{world.unit(attacker)};
  auto members = world.members(id);
  bool player_group = player >= 0 && std::ranges::find(members, size_t(player)) != members.end();
  if(attacker == player && player_group && !s.complaint) {
    s.complaint = 40000;
    world.message(id, 8);
  }
  if(out(b) || b.side == a.side) {
    return;
  }
  world.contact(id, attacker);
  s.under_fire = 30000;
  if(player_group) {
    s.accumulated = wrap_long(int64_t(s.accumulated) + damage);
    if(s.accumulated < 8000) {
      return;
    }
  }
  auto flags = mask(s);
  if(a.player || s.retarget || (attacker == a.target && (flags & 2))) {
    return;
  }
  s.retarget = 10000;
  if(!(flags & 2) && !members.empty() && world.unit(members.front()).player) {
    if(b.kind == combat_kind::herc) {
      world.message(id, 3);
    }
    if(world.unit(members.front()).target == attacker) {
      a.courtesy = false;
    }
  }
  if(flags & 4) {
    auto point = world.goal(id);
    auto pick = world.defence(id, point);
    if((pick < 0 || world.unit(pick).target != int(id)) && s.standing == 4) {
      pick = s.standing_target;
    }
    if(pick < 0) {
      pick = attacker;
    }
    world.select(id, pick);
    if(world.unit(pick).kind == combat_kind::herc) {
      world.install(id, herc_state::driving_off);
      select_aim_component(id, random, world);
    } else {
      world.ordered(id, pick);
    }
  } else if(!(flags & 8)) {
    auto old = a.target;
    auto pick = world.acquire(id, 36, 0);
    if((pick < 0 || world.unit(pick).target != int(id)) && s.standing == 4) {
      if(s.standing_target < 0 || world.unit(s.standing_target).immobile ||
         world.unit(s.standing_target).destroyed) {
        s.standing = 0;
      } else {
        pick = s.standing_target;
      }
    }
    world.select(id, pick);
    if(pick >= 0) {
      s.keep_target = true;
      world.reassess(id);
    } else if(old >= 0) {
      world.initial(id);
    }
  }
}
void tick_herc_policy(herc_policy_state &s, int16_t delta) {
  s.retarget = countdown_long(s.retarget, delta);
  s.complaint = countdown_long(s.complaint, delta);
  s.radar_silence = countdown(s.radar_silence, delta);
  s.under_fire = countdown_long(s.under_fire, delta);
  if(!s.under_fire) {
    s.accumulated = 0;
  }
}
} // namespace earthsiege2

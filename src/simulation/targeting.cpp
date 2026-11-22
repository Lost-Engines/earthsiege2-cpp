#include "targeting.h"
#include <algorithm>
#include <limits>
#include "fixed_math.h"
namespace earthsiege2 {
namespace {
auto contact(combatant const &a, int id)->bool {
  return std::ranges::find(a.contacts, id) != a.contacts.end();
}
} // anonymous namespace
auto combat_distance(combatant const &a, combatant const &b)->int32_t {
  vec3<int32_t> delta{};
  for(size_t i{0}; i < 3; ++i) {
    delta[i] = wrap_long(int64_t(a.position[i]) - b.position[i]);
  }
  return fast_distance(delta);
}
auto known_contact(combatant const &a, combatant const &b)->bool {
  return (b.radar && combat_distance(a, b) < 1000000) || contact(a, b.id);
}
auto player_targetable(combatant const &a, combatant const &b, bool short_range)->bool {
  auto d = combat_distance(a, b);
  return !(b.immobile || b.destroyed || a.side == b.side) &&
         ((b.radar && d < 200000) || (contact(a, b.id) && d < (short_range ? 30000 : 60000)));
}
auto designated_target(combatant const &a, combatant const &b)->bool {
  return a.order_verb == 0 &&
         (a.order_kind == 0 ? b.group == a.order_group
                            : a.order_kind >= 1 && a.order_kind <= 3 && b.id == a.order_target);
}
auto ai_targetable(combatant const &a, combatant const &b, int16_t mask, int16_t objective, int selected)
->bool {
  if(a.side == b.side || b.destroyed || b.collapsed || b.invulnerable || !known_contact(a, b)) {
    return false;
  }
  if((mask & 16) && a.kind == b.kind) {
    return false;
  }
  if(b.kind == combat_kind::aircraft && (b.unarmed || b.immobile || b.destroyed)) {
    return false;
  }
  if(a.leader_player && objective == 3 && b.id == a.resolved_order_target) {
    return false;
  }
  return !(a.courtesy && b.id == selected);
}
auto forward_target(combatant const &a, combatant const &b, bool spectator)->bool {
  auto e = wrap_word(point_bearing(b.position, a.position) - a.heading + (spectator ? 0 : a.twist));
  return e > -9000 && e < 9000;
}
auto nearest_player_target(std::span<combatant const> objects, combatant const &a, bool short_range)->int {
  auto closest = std::numeric_limits<int32_t>::max();
  int found{-1};
  for(auto const &b : objects) {
    if((b.kind == combat_kind::herc || b.kind == combat_kind::aircraft) &&
       player_targetable(a, b, short_range)) {
      auto d = combat_distance(a, b);
      if(d < closest) {
        closest = d;
        found = b.id;
      }
    }
  }
  return found;
}
auto player_shortlist(std::span<combatant const> objects, combatant const &a, bool short_range,
                      combatant const *gate_observer, bool spectator)->std::vector<int> {
  auto const &gate{gate_observer ? *gate_observer : a};
  std::array<std::vector<std::pair<int32_t, int>>, 4> buckets;
  for(auto const &b : objects) {
    if(!player_targetable(gate, b, short_range) || !forward_target(gate, b, spectator)) {
      continue;
    }
    auto e = angle_magnitude(point_bearing(b.position, a.position) - a.heading + a.twist);
    auto &bucket{buckets[std::min(e >> 10, 3)]};
    auto distance = combat_distance(a, b);
    auto at = std::ranges::find_if(bucket, [&](auto const &item){return distance < item.first;});
    bucket.insert(at, {distance, b.id});
    if(bucket.size() > 4) {
      bucket.pop_back();
    }
  }
  std::vector<int> result;
  for(auto const &bucket : buckets) {
    for(auto const &[distance, id] : bucket) {
      if(result.size() < 4) {
        result.push_back(id);
      }
    }
  }
  return result;
}
auto cycle_target(std::span<int const> list, int old_head, int selection)->int {
  if(list.empty()) {
    return -1;
  }
  auto it = std::ranges::find(list, selection);
  if((list[0] == old_head || list[0] == selection) && it != list.end() && it + 1 != list.end()) {
    return *(it + 1);
  }
  return list[0];
}
auto relative_rating(combatant const &a, combatant const &b, random_state &random)->int {
  if(a.kind != combat_kind::herc) {
    return 1;
  }
  if(b.kind != combat_kind::herc) {
    return 0;
  }
  auto own = wrap_word(a.rating + (random.next() & 1000)),
       other = wrap_word(b.rating + (random.next() & 1000));
  auto delta = wrap_word(own - other);
  return angle_magnitude(delta) < 400 ? 1 : other > own ? 2 : 0;
}
auto acquire_target(std::span<combatant const> objects, combatant const &a, int16_t mask, int16_t limit,
                    random_state &random, int16_t objective, int selected)->target_acquisition {
  int tier = a.order_verb == 3 ? 0 : 1;
  int best_score{0};
  target_acquisition result;
  for(auto const &b : objects) {
    if(!ai_targetable(a, b, mask, objective, selected)) {
      continue;
    }
    bool ordered = designated_target(a, b);
    int t = 2 * int(ordered || !(mask & 1)) + int(!(b.unarmed || b.immobile || b.destroyed));
    if(b.immobile && !(ordered && a.side != 0)) {
      continue;
    }
    if(t < tier) {
      continue;
    }
    auto d = combat_distance(a, b);
    if(d > (ordered ? 1000000 : 100000)) {
      continue;
    }
    auto angle = (mask & 32) ? 0 : angle_magnitude(point_bearing(b.position, a.position) - a.heading);
    if(!(mask & 32) && limit && angle > limit) {
      continue;
    }
    auto bscore = 4096 - (angle >> 3);
    auto score = (70 * bscore) >> 10;
    if(d < 60000) {
      score = std::max(score, bscore / std::max(d >> 12, 1));
    }
    auto rating = relative_rating(a, b, random);
    auto mul{[&](int factor){score = wrap_word((wrap_word(score) * factor) >> 10);}};
    if(!(mask & 2) && b.target == a.id) {
      mul(std::array{1500, 2000, 2500}[rating]);
    }
    if(b.descriptor && !b.committed && !b.player) {
      mul(std::array{600, 400, 200}[rating]);
    }
    if(b.target != -1 && b.target != a.id) {
      mul(std::array{700, 850, 1000}[rating]);
    }
    auto kind = b.kind == combat_kind::structure && b.target == a.id ? 0 : int(b.kind);
    mul(std::array{1500, 700, 500, 500}.at(kind));
    auto holders = b.holders - int(b.id == a.target);
    if(!(mask & 4) && holders) {
      score /= holders + 1;
    }
    result.scores.push_back({b.id, wrap_word(t), wrap_word(score)});
    if(score > best_score || t > tier) {
      result.winner = b.id;
      best_score = score;
      tier = t;
    }
  }
  return result;
}
} // namespace earthsiege2

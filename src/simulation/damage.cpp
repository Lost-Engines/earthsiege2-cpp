#include "damage.h"
#include <algorithm>
#include <stdexcept>
#include "fixed_math.h"
namespace earthsiege2 {
auto add_damage(int16_t &current, int16_t maximum, int16_t &incoming)->bool {
  if(current >= 0) {
    int total = int(current) + incoming;
    if(total >= maximum) {
      current = -1;
      incoming = wrap_word(total - maximum);
      return true;
    }
    current = wrap_word(total);
  }
  return current < 0;
}
component_health::component_health(damage_table const &t)
    : main(t.pieces.size()),
      internals(t.internals.size()),
      active(t.pieces.size()) {
  for(size_t i{0}; i < t.pieces.size(); ++i) {
    active[i] = !t.pieces[i].dependents.empty();
  }
}
auto component_health::readouts(damage_table const &t) const->std::array<int16_t, 42> {
  std::array<int16_t, 42> result{};
  for(size_t i{0}; i < 19; ++i) {
    int maximum = t.pieces.at(i).armour;
    if(main.at(i) < 0) {
      result[i + 1] = 256;
    } else {
      if(!maximum) {
        throw std::runtime_error{"zero armour diagram capacity"};
      }
      result[i + 1] = wrap_word(int(main[i]) * 256 / maximum);
    }
  }
  for(size_t i{0}; i < 12; ++i) {
    int maximum = t.internals.at(i);
    result[20 + i] = !maximum ? 0 : internals.at(i) < 0 ? 256 : wrap_word(int(internals[i]) * 256 / maximum);
  }
  for(size_t i{0}; i < 10; ++i) {
    int armour = t.pieces.at(19 + i).armour;
    int internal = t.internals.at(12 + i);
    int value = (main.at(19 + i) < 0 ? armour : main[19 + i]) +
                (internals.at(12 + i) < 0 ? internal : internals[12 + i]);
    if(!(armour + internal)) {
      throw std::runtime_error{"zero weapon diagram capacity"};
    }
    result[32 + i] = wrap_word(value * 256 / (armour + internal));
  }
  return result;
}
auto component_health::maximum(damage_table const &t, size_t index) const->int32_t {
  int32_t sum = t.pieces.at(index).armour;
  for(auto const &d : t.pieces[index].dependents) {
    sum += t.internals.at(d[1]);
  }
  return sum;
}
auto component_health::percent(damage_table const &t, size_t index) const->int16_t {
  auto max = maximum(t, index);
  if(!max) {
    throw std::runtime_error{"component has zero maximum damage"};
  }
  int32_t value = main.at(index) < 0 ? t.pieces.at(index).armour : main[index];
  for(auto const &d : t.pieces[index].dependents) {
    value += internals.at(d[1]) < 0 ? t.internals.at(d[1]) : internals[d[1]];
  }
  return wrap_word((int64_t(value) * 256) / max);
}
auto component_health::internal_percent(damage_table const &t, size_t index) const->int16_t {
  if(internals.at(index) < 0) {
    return 256;
  }
  if(!t.internals.at(index)) {
    throw std::runtime_error{"internal has zero maximum damage"};
  }
  return wrap_word((int(internals[index]) * 256) / t.internals[index]);
}
auto component_health::fully_destroyed(damage_table const &t, size_t index) const->bool {
  return main.at(index) < 0 &&
         std::ranges::all_of(
             t.pieces.at(index).dependents, [&](auto const &d){return internals.at(d[1]) < 0;});
}
auto component_health::overall_percent(damage_table const &t) const->int16_t {
  int32_t sum{0};
  int32_t max{0};
  for(size_t i{0}; i < main.size(); ++i) {
    max += t.pieces.at(i).armour;
    sum += main[i] < 0 ? t.pieces[i].armour : main[i];
  }
  for(size_t i{0}; i < internals.size(); ++i) {
    max += t.internals.at(i);
    sum += internals[i] < 0 ? t.internals[i] : internals[i];
  }
  if(!max) {
    throw std::runtime_error{"zero health capacity"};
  }
  return wrap_word((int64_t(sum) * 256) / max);
}
auto component_health::spill(damage_table const &t, size_t index, int16_t incoming, random_state &random)
->bool {
  auto const &piece{t.pieces.at(index)};
  while(true) {
    int32_t total{0};
    for(auto const &d : piece.dependents) {
      if(internals.at(d[1]) >= 0) {
        total += d[0];
      }
    }
    if(!total) {
      return true;
    }
    int pick = (random.next() & 32767) % total;
    int chosen{-1};
    for(auto const &d : piece.dependents) {
      if(internals.at(d[1]) >= 0) {
        pick -= d[0];
        if(pick < 0) {
          chosen = d[1];
          break;
        }
      }
    }
    if(chosen < 0) {
      throw std::runtime_error{"invalid internal damage weights"};
    }
    if(!add_damage(internals[chosen], t.internals.at(chosen), incoming)) {
      return false;
    }
  }
}
auto component_health::apply(damage_table const &t, size_t index, int16_t incoming, random_state &random,
                             damage_effects &effects)->bool {
  auto const &piece{t.pieces.at(index)};
  if(!add_damage(main.at(index), piece.armour, incoming) || !spill(t, index, incoming, random) ||
     !(piece.flags & 1)) {
    return false;
  }
  std::vector<size_t> pending{index};
  bool major_effect{false};
  while(!pending.empty()) {
    auto i = pending.back();
    pending.pop_back();
    if(!active.at(i)) {
      continue;
    }
    main[i] = -1;
    active[i] = 0;
    spill(t, i, 32000, random);
    effects.destroyed(i, major_effect);
    for(size_t j{0}; j < t.pieces.size(); ++j) {
      if(active[j] && t.pieces[j].parent == int(i)) {
        pending.push_back(j);
      }
    }
  }
  return true;
}
auto recharge_shields(shield_state &s, int16_t budget)->int16_t {
  auto total = wrap_word(s.front + s.rear);
  auto deficit = wrap_word(s.capacity - total);
  auto charge = std::min({budget, int16_t(5), deficit});
  total = wrap_word(total + charge);
  auto target = wrap_word((int(s.balance) * total) >> 10);
  s.front = approach(s.front, target, deficit < 0 ? 10000 : 65).first;
  s.rear = wrap_word(total - s.front);
  return wrap_word(budget - charge);
}
auto hit_shield(shield_state &s, bool front, int16_t incoming)->int16_t {
  auto &level{front ? s.front : s.rear};
  level = wrap_word(level - ((int(incoming) * 1000) >> 10));
  int16_t excess{0};
  if(level < 0) {
    excess = wrap_word((-int(level) * 1024) / 1000);
    level = 0;
  }
  return excess;
}
} // namespace earthsiege2

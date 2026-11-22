#include "economy.h"
#include <algorithm>
#include <stdexcept>
#include "simulation/fixed_math.h"

namespace earthsiege2 {
namespace {
std::array<std::array<int, 3>, 6> constexpr facets{
    {{0, 1, -1}, {2, 4, -1}, {3, 5, -1}, {6, -1, -1}, {7, 9, 11}, {8, 10, 12}}};
std::array<int16_t, 6> constexpr targets{100, 89, 79, 59, 29, 0}, floors{90, 80, 60, 30, 1, 0};
auto repair_level(int condition)->size_t {
  for(size_t i{0}; i < floors.size(); ++i) {
    if(condition >= floors[i]) {
      return i;
    }
  }
  return floors.size() - 1;
}
void apply_repair(hangar_machine &h, int16_t target) {
  std::fill_n(h.condition.begin(), 22, target);
  for(size_t i{0}; i < h.mounts.size(); ++i) {
    h.condition[23 + i] = h.mounts[i] && h.mounts[i]->weapon ? target : 100;
  }
}
} // anonymous namespace
auto external_condition(hangar_machine const &h, size_t group)->int16_t {
  int total{0};
  int count{0};
  for(auto i : facets.at(group)) {
    if(i >= 0) {
      total += h.condition[i];
      ++count;
    }
  }
  return wrap_word(total / count);
}
auto overall_condition(hangar_machine const &h)->int16_t {
  int16_t sum{0};
  for(size_t i{0}; i < 22; ++i) {
    sum = wrap_word(sum + h.condition[i]);
  }
  for(size_t i{0}; i < h.mounts.size(); ++i) {
    sum = wrap_word(sum + h.condition[23 + i]);
  }
  return sum / static_cast<int>(22 + h.mounts.size());
}
void add_stock(saved_game &g, weapon_unit unit) {
  auto &stock{g.inventory.at(unit.weapon).units};
  stock.insert(stock.begin(), unit);
}
campaign_economy::campaign_economy(resource_store const &resources, campaign_catalog const &c) : catalog{c} {
  binary_reader f{resources.read("gam/damage.dat", program::shell), "repair values"};
  auto scale{f.integer<int16_t>()};
  std::array<int16_t, 6> groups;
  std::array<int16_t, 9> components;
  for(auto &v : groups) {
    v = f.integer<int16_t>();
  }
  for(auto &v : components) {
    v = f.integer<int16_t>();
  }
  for(size_t t{0}; t < 9; ++t) {
    auto price{catalog.chassis[t][4] * 1000};
    for(size_t i{0}; i < 6; ++i) {
      external[t][i] = wrap_word(fixed_multiply(scale, fixed_multiply(groups[i], price, 10), 10));
    }
    for(size_t i{0}; i < 9; ++i) {
      internal[t][i] = wrap_word(fixed_multiply(scale, fixed_multiply(components[i], price, 10), 10));
    }
  }
  auto weapon_scale{f.integer<int16_t>()};
  if(f.integer<uint16_t>() != 33) {
    f.fail("invalid weapon value count");
  }
  for(auto &v : weapons) {
    v = wrap_word(fixed_multiply(weapon_scale, f.integer<int16_t>(), 10));
  }
  f.require_end();
}
auto campaign_economy::weapon_price(int16_t id) const->int32_t {
  return static_cast<uint16_t>(catalog.weapons.at(id).price_tons * 1000);
}
auto campaign_economy::repair_cost(hangar_machine const &h, int16_t target) const->int32_t {
  int cost{0};
  auto item{[&](int value, int condition){
    if(condition < target) {
      cost += (target - condition) * value / 100;
    }
  }};
  for(size_t i{0}; i < 6; ++i) {
    item(external.at(h.index)[i], external_condition(h, i));
  }
  for(size_t i{0}; i < 9; ++i) {
    item(internal.at(h.index)[i], h.condition[13 + i]);
  }
  for(size_t i{0}; i < h.mounts.size(); ++i) {
    if(h.mounts[i] && h.mounts[i]->weapon && h.condition[23 + i]) {
      item(weapons.at(h.mounts[i]->weapon), h.condition[23 + i]);
    }
  }
  return cost;
}
auto campaign_economy::item_condition(hangar_machine const &h, int category, int index) const->int16_t {
  if(category == 0) {
    return external_condition(h, index);
  }
  return h.condition.at((category == 1 ? 13 : 23) + index);
}
auto campaign_economy::item_repair_cost(hangar_machine const &h, int category, int index) const->int32_t {
  int value = category == 0 ? external.at(h.index).at(index)
              : category == 1 ? internal.at(h.index).at(index)
                              : weapons.at(h.mounts.at(index) ? h.mounts[index]->weapon : 0);
  auto condition = item_condition(h, category, index);
  auto level = repair_level(condition);
  int target = level ? floors[level - 1] : 100;
  return condition >= target ? 0 : (target - condition) * value / 100;
}
auto campaign_economy::repair_item(hangar_machine &h, int category, int index) const->int32_t {
  auto cost = item_repair_cost(h, category, index);
  auto level = repair_level(item_condition(h, category, index));
  int16_t target = level ? floors[level - 1] : 100;
  if(category == 0) {
    for(auto i : facets.at(index)) {
      if(i >= 0) {
        h.condition[i] = target;
      }
    }
  } else {
    h.condition.at((category == 1 ? 13 : 23) + index) = target;
  }
  return cost;
}
auto campaign_economy::repair_all(hangar_machine &h) const->int32_t {
  auto cost = repair_cost(h, 100);
  apply_repair(h, 100);
  return cost;
}
auto campaign_economy::stock_scrap_value(saved_game const &g, int weapon) const->int32_t {
  auto count = g.inventory.at(weapon).units.size();
  return count ? std::max<int>(1, weapon_price(weapon) / 1000 * int(count) / 10) * 1000 : 0;
}
auto campaign_economy::scrap_stock(saved_game &g, int weapon) const->int32_t {
  auto value = stock_scrap_value(g, weapon);
  g.inventory.at(weapon).units.clear();
  return value;
}
auto campaign_economy::auto_repair(hangar_machine &h, int32_t budget) const->int32_t {
  size_t level{0};
  auto cost{repair_cost(h, targets[level])};
  auto max_level{repair_level(overall_condition(h))};
  while(static_cast<uint32_t>(cost) > static_cast<uint32_t>(budget) && level < max_level) {
    cost = repair_cost(h, targets[++level]);
  }
  if(static_cast<uint32_t>(cost) >= static_cast<uint32_t>(budget)) {
    return 0;
  }
  apply_repair(h, targets[level]);
  return cost;
}
auto campaign_economy::scrap_value(hangar_machine const &h) const->int32_t {
  if(h.progress < 100) {
    return ((100 - h.progress) / 100) * catalog.chassis.at(h.type)[4] * 1000;
  }
  int value{0};
  for(size_t i{0}; i < 6; ++i) {
    value += external_condition(h, i) * external.at(h.type)[i] / 100;
  }
  for(size_t i{0}; i < 9; ++i) {
    value += h.condition[13 + i] * internal.at(h.type)[i] / 100;
  }
  for(size_t i{0}; i < h.mounts.size(); ++i) {
    if(h.condition[23 + i] < 80) {
      value += h.condition[23 + i] * weapons.at(h.mounts[i] ? h.mounts[i]->weapon : 0) / 100;
    }
  }
  return value;
}
void campaign_economy::strip_mounts(saved_game &g, hangar_machine &h) const {
  for(size_t i{0}; i < h.mounts.size(); ++i) {
    if(h.mounts[i]) {
      if(h.condition[23 + i] >= 80) {
        add_stock(g, *h.mounts[i]);
      }
      h.mounts[i].reset();
    }
  }
}
auto campaign_economy::scrap_hangar(saved_game &g, size_t bay) const->int32_t {
  auto &h{g.hangar.at(bay)};
  if(!h) {
    return 0;
  }
  auto value{scrap_value(*h)};
  strip_mounts(g, *h);
  h.reset();
  return value;
}
void campaign_economy::fit_weapon(saved_game &g, size_t bay, size_t slot, int16_t id) const {
  auto &h{g.hangar.at(bay).value()};
  auto &mount{h.mounts.at(slot)};
  if(mount) {
    add_stock(g, *mount);
  }
  mount.reset();
  if(!id) {
    h.condition[23 + slot] = 100;
    return;
  }
  auto &stock{g.inventory.at(id).units};
  if(stock.empty()) {
    return;
  }
  mount = stock.front();
  stock.erase(stock.begin());
  h.condition[23 + slot] = mount->fitted_condition;
  mount->ammunition = id >= 13 && id <= 15 ? 1 : 5;
}
auto campaign_economy::queued_total(saved_game const &g) const->int32_t {
  int total{0};
  for(auto const &q : g.build_queue) {
    if(q[1]) {
      total += weapon_price(q[1]);
    }
  }
  return total;
}
auto campaign_economy::enqueue(saved_game &g, int16_t id) const->bool {
  for(auto &q : g.build_queue) {
    if(!q[1]) {
      q[1] = id;
      --g.free_build_slots;
      return true;
    }
  }
  return false;
}
void campaign_economy::dequeue(saved_game &g, int16_t id) const {
  for(auto &q : g.build_queue) {
    if(q[1] == id) {
      q[1] = 0;
      ++g.free_build_slots;
    }
  }
}
auto campaign_economy::deliver_queue(saved_game &g) const->int32_t {
  int cost{0};
  for(auto const &q : g.build_queue) {
    if(q[1]) {
      auto unit{new_weapon_unit(q[1])};
      if(q[1] >= 13 && q[1] <= 16) {
        unit.ammunition = 1;
      }
      add_stock(g, unit);
      cost += weapon_price(q[1]);
    }
  }
  return cost;
}
void campaign_economy::refresh_queue(saved_game &g, bool manual) const {
  if(manual) {
    auto total{queued_total(g)};
    for(auto &q : g.build_queue) {
      if(static_cast<uint32_t>(total) <= static_cast<uint32_t>(g.salvage)) {
        break;
      }
      if(q[1]) {
        total -= weapon_price(q[1]);
        q[1] = 0;
        ++g.free_build_slots;
      }
    }
    return;
  }
  g.free_build_slots = 5;
  for(auto &q : g.build_queue) {
    q[1] = 0;
  }
  int total{0};
  for(int rank{0}; rank < 33 && g.free_build_slots; ++rank) {
    auto it{std::ranges::find_if(catalog.weapons,
                                 [rank](auto const &w){return w.rank == rank && w.rank != 99;})};
    if(it == catalog.weapons.end()) {
      continue;
    }
    auto id{static_cast<int16_t>(it - catalog.weapons.begin())};
    auto const &stock{g.inventory[id]};
    auto next{total + weapon_price(id)};
    if(stock.unlocked && stock.units.size() < 2 &&
       static_cast<uint32_t>(next) < static_cast<uint32_t>(g.salvage)) {
      enqueue(g, id);
      total = next;
    }
  }
}
void campaign_economy::advance_builds(saved_game &g) const {
  for(auto &h : g.hangar) {
    if(h && h->build_missions) {
      --h->build_missions;
      auto duration{catalog.chassis.at(h->index)[6]};
      if(!duration) {
        throw std::runtime_error{"unfinished chassis has no build duration"};
      }
      h->progress = (duration - h->build_missions) * 100 / duration;
    }
  }
}
auto campaign_economy::order_chassis(saved_game &g, size_t bay, int16_t type) const->int32_t {
  auto h{catalog.practice_fits.at(type)};
  for(auto &m : h.mounts) {
    m.reset();
  }
  h.progress = 0;
  h.build_missions = catalog.chassis.at(type)[6];
  g.hangar.at(bay) = std::move(h);
  return catalog.chassis[type][4] * 1000;
}
} // namespace earthsiege2

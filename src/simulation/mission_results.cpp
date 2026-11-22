#include "mission_results.h"
#include <stdexcept>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto salvage_condition(int16_t reading)->int16_t {
  return wrap_word(int(wrap_word(256 - int(reading))) * 100 >> 8);
}
auto machine_conditions(component_health const &h, damage_table const &t)->std::array<int16_t, 33> {
  std::array<int16_t, 33> result;
  auto readout{[](int damage, int maximum)->int16_t {
    return damage < 0 ? 256 : maximum ? wrap_word((damage * 256) / maximum) : 0;
  }};
  for(size_t i{0}; i < 13; ++i) {
    result[i] = salvage_condition(readout(h.main.at(i), t.pieces.at(i).armour));
  }
  for(size_t i{0}; i < 10; ++i) {
    result[13 + i] = salvage_condition(readout(h.internals.at(i), t.internals.at(i)));
  }
  for(size_t i{0}; i < 10; ++i) {
    int a = t.pieces.at(19 + i).armour;
    int b = t.internals.at(12 + i);
    int taken =
        (h.main.at(19 + i) < 0 ? a : h.main[19 + i]) + (h.internals.at(12 + i) < 0 ? b : h.internals[12 + i]);
    result[23 + i] = salvage_condition(readout(taken, a + b));
  }
  return result;
}
auto weighted_armour_remaining(component_health const &h, damage_table const &t)->int32_t {
  std::array constexpr main{3000, 3000, 1000, 1000, 2000, 2000, 1000, 2000, 2000, 1000,
                            1000, 500, 500, 2000, 2000, 1000, 1000, 500, 500};
  std::array constexpr internal{1500, 1500, 0, 0, 1000, 3000, 1000, 1000, 1000, 0, 1500, 1500};
  int32_t total{0};
  for(size_t i{0}; i < main.size(); ++i) {
    int maximum = t.pieces.at(i).armour;
    int taken = h.main.at(i);
    if(h.active.at(i) && maximum && taken >= 0 && taken < 150) {
      total += (maximum - taken) * main[i] / maximum;
    }
  }
  for(size_t i{0}; i < internal.size(); ++i) {
    int maximum = t.internals.at(i);
    int taken = h.internals.at(i);
    if(maximum && taken >= 0 && taken < 150) {
      total += (maximum - taken) * internal[i] / maximum;
    }
  }
  return total;
}
auto wreck_salvage(result_actor const &a, std::vector<std::array<int16_t, 2>> &weapons)->int32_t {
  if(a.no_salvage || !a.health || !a.table) {
    return 0;
  }
  for(auto const &mount : a.mounts) {
    auto reading = a.health->percent(*a.table, 19 + mount.slot);
    if(reading < 128) {
      weapons.push_back({mount.weapon, salvage_condition(reading)});
    }
  }
  int scale = a.salvage_scale;
  if(a.health->percent(*a.table, 0) == 256) {
    scale >>= 1;
  }
  return fixed_multiply(weighted_armour_remaining(*a.health, *a.table), scale, 10);
}
auto collect_mission_results(bool success, int16_t bonus, std::span<result_actor const> actors, size_t player,
                             std::span<size_t const> squad, std::span<std::array<int16_t, 2> const> recovered)
->mission_results {
  if(player >= actors.size()) {
    throw std::runtime_error{"mission results have no player"};
  }
  mission_results r;
  r.outcome = success;
  r.recovered_weapons.assign(recovered.begin(), recovered.end());
  int32_t salvage{0};
  for(size_t i = actors.size(); i-- > 0;) {
    auto const &a{actors[i]};
    if(a.side != actors[player].side && (a.destroyed || a.immobile)) {
      salvage = wrap_long(int64_t(salvage) + wreck_salvage(a, r.recovered_weapons));
    }
  }
  r.salvage = wrap_long(int64_t(fixed_multiply(salvage, 2500, 10)) + int64_t(bonus) * 25000);
  for(auto i : squad) {
    if(i >= actors.size()) {
      throw std::runtime_error{"mission result squad index is invalid"};
    }
    auto const &a{actors[i]};
    mission_results::machine m;
    if(a.health && a.table) {
      m.condition = machine_conditions(*a.health, *a.table);
    } else {
      m.condition.fill(100);
    }
    m.herc_kills = a.kills[0];
    m.base_kills = a.kills[1];
    m.flyer_kills = a.kills[2];
    r.machines.push_back(m);
  }
  return r;
}
} // namespace earthsiege2

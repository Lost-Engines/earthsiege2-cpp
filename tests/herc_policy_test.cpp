#include <cstdlib>
#include <iostream>
#include <numeric>
#include "simulation/fixed_math.h"
#include "simulation/herc_policy.h"
#include "support/combat_fixture.h"
using earthsiege2::behaviour_family;
using earthsiege2::binary_reader;
using earthsiege2::check_retreat;
using earthsiege2::combatant;
using earthsiege2::component_health;
using earthsiege2::damage_table;
using earthsiege2::descriptor;
using earthsiege2::herc_policy_state;
using earthsiege2::herc_policy_world;
using earthsiege2::herc_state;
using earthsiege2::policy_health;
using earthsiege2::random_state;
using earthsiege2::react_to_fire;
using earthsiege2::read_damage_table;
using earthsiege2::read_file;
using earthsiege2::reassess_herc;
using earthsiege2::select_aim_component;
using earthsiege2::vec3;
namespace {
struct world : herc_policy_world {
  std::vector<combatant> units;
  std::vector<herc_policy_state> states;
  std::vector<int16_t> arms;
  std::vector<size_t> ids;
  std::vector<size_t> group;
  damage_table table;
  component_health own;
  component_health other;
  policy_health info;
  int acquired{-1};
  int defender{-1};
  uint16_t jitter{0};
  std::vector<std::vector<int32_t>> events;
  explicit world(damage_table t)
    : table{std::move(t)},
      own{table},
      other{table} {
    info.table = &table;
    info.components = &own;
  }
  auto actors() const->std::span<size_t const> override {
    return ids;
  }
  auto members(size_t) const->std::span<size_t const> override {
    return group;
  }
  auto unit(size_t id)->combatant & override {
    return units.at(id);
  }
  auto policy(size_t id)->herc_policy_state & override {
    return states.at(id);
  }
  auto health(size_t id) const->policy_health override {
    auto h = info;
    h.components = id ? &other : &own;
    h.armament = arms.at(id);
    return h;
  }
  void install(size_t id, herc_state state) override {
    states.at(id).brain.install(behaviour_family::herc, int16_t(state), jitter);
    units.at(id).committed = descriptor(behaviour_family::herc, int16_t(state)).mask & 2;
  }
  void select(size_t id, int target) override {
    auto &a{units.at(id)};
    if(a.target == target) {
      return;
    }
    if(a.target >= 0) {
      --units.at(a.target).holders;
    }
    a.target = target;
    if(target >= 0) {
      ++units.at(target).holders;
    }
    states.at(id).changed = true;
  }
  void initial(size_t id) override {
    events.push_back({0, int32_t(id)});
  }
  void reassess(size_t id) override {
    events.push_back({1, int32_t(id)});
  }
  auto acquire(size_t id, int16_t mask, int16_t cone)->int override {
    events.push_back({2, int32_t(id), mask, cone});
    return acquired;
  }
  void message(size_t id, int value) override {
    events.push_back({3, int32_t(id), value, 0});
  }
  void contact(size_t id, int target) override {
    events.push_back({4, int32_t(id), target, 0});
  }
  auto goal(size_t id)->vec3<int32_t> override {
    events.push_back({5, int32_t(id)});
    return {};
  }
  auto defence(size_t id, vec3<int32_t> const &)->int override {
    events.push_back({6, int32_t(id)});
    return defender;
  }
  void ordered(size_t id, int target) override {
    events.push_back({7, int32_t(id), target});
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected native HERC policy fixture"};
    }
    auto raw = read_file(argv[1]);
    binary_reader f{raw, "HERC policy"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2POL01") {
      f.fail("magic");
    }
    std::vector<damage_table> tables;
    auto count = f.integer<uint16_t>();
    for(int i{0}; i < count; ++i) {
      tables.push_back(read_damage_table(f.take(f.integer<uint32_t>())));
    }
    auto cases = f.integer<uint32_t>();
    size_t callbacks{0};
    for(uint32_t i{0}; i < cases; ++i) {
      auto op = f.integer<uint8_t>();
      world w{tables.at(f.integer<uint16_t>())};
      for(auto *v : {&w.own.main, &w.own.internals, &w.other.active}) {
        for(auto &x : *v) {
          x = f.integer<int16_t>();
        }
      }
      auto n = f.integer<uint8_t>();
      w.states.resize(n);
      w.ids.resize(n);
      std::iota(w.ids.begin(), w.ids.end(), 0);
      for(size_t j{0}; j < n; ++j) {
        w.units.push_back(earthsiege2::fixture::combat_unit(f));
        w.install(j, herc_state(f.integer<int16_t>()));
        w.arms.push_back(f.integer<int16_t>());
      }
      w.group.resize(f.integer<uint8_t>());
      for(auto &x : w.group) {
        x = f.integer<int16_t>();
      }
      auto &s{w.states[0]};
      auto &a{w.units[0]};
      w.info.weapon_count = f.integer<int16_t>();
      auto pod = f.integer<int16_t>();
      if(pod >= 0) {
        w.info.targeting_damage = pod;
      }
      w.info.mobility = f.integer<int16_t>();
      s.fear = f.integer<int16_t>();
      s.aim_component = f.integer<int16_t>();
      s.standing = f.integer<int16_t>();
      s.standing_target = f.integer<int16_t>();
      s.radar_silence = f.integer<int16_t>();
      for(auto *x :
          {&w.info.legs_damaged, &w.info.legs_crippled, &s.keep_target, &s.force_radar, &s.radar_enabled}) {
        *x = f.integer<uint8_t>();
      }
      for(auto *x : {&s.retarget, &s.complaint, &s.under_fire, &s.accumulated}) {
        *x = f.integer<int32_t>();
      }
      random_state random{f.integer<int16_t>()};
      w.acquired = f.integer<int16_t>();
      w.defender = f.integer<int16_t>();
      auto player = f.integer<int16_t>();
      auto attacker = f.integer<int16_t>();
      auto amount = f.integer<int16_t>();
      bool expected_return = f.integer<uint8_t>();
      bool actual{false};
      switch(op) {
      case 0:
        actual = check_retreat(0, w);
        break;
      case 1:
        select_aim_component(0, random, w);
        break;
      case 2:
        reassess_herc(0, random, w);
        break;
      case 3:
        react_to_fire(0, attacker, amount, player, random, w);
        break;
      default:
        f.fail("operation");
      }
      auto check{[&](auto actual, auto expected, std::string const &field){
        if(actual != expected) {
          f.fail("case " + std::to_string(i) + " op " + std::to_string(op) + " " + field + " got " +
                 std::to_string(actual) + " expected " + std::to_string(expected));
        }
      }};
      check(actual, expected_return, "return");
      for(auto [value, name] : std::array<std::pair<int, std::string_view>, 4>{
              {{s.brain.index, "state"}, {a.target, "target"}, {s.fear, "fear"}, {s.aim_component, "aim"}}}) {
        check(value, f.integer<int16_t>(), std::string{name});
      }
      for(auto const &unit : w.units) {
        check(unit.holders, f.integer<int16_t>(), "holders");
      }
      for(auto b : {s.radar_enabled, s.keep_target, s.changed}) {
        check(b, bool(f.integer<uint8_t>()), "flag");
      }
      for(auto v : {s.retarget, s.complaint, s.under_fire, s.accumulated}) {
        check(v, f.integer<int32_t>(), "timer");
      }
      check(a.courtesy, bool(f.integer<uint8_t>()), "courtesy");
      check(s.standing, f.integer<int16_t>(), "standing");
      std::vector<std::vector<int32_t>> events(f.integer<uint16_t>());
      for(auto &e : events) {
        e.push_back(f.integer<uint8_t>());
        auto length = f.integer<uint8_t>();
        for(int j{0}; j < length; ++j) {
          e.push_back(f.integer<int32_t>());
        }
      }
      if(events != w.events) {
        f.fail("case " + std::to_string(i) + " ordered callbacks");
      }
      earthsiege2::fixture::random_matches(f, random);
      callbacks += events.size();
    }
    f.require_end();
    std::cout << cases << " original HERC decisions and " << callbacks << " ordered callbacks match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

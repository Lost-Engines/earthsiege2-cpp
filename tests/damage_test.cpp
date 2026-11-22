#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/damage.h"
#include "support/combat_fixture.h"
using earthsiege2::add_damage;
using earthsiege2::binary_reader;
using earthsiege2::component_health;
using earthsiege2::damage_effects;
using earthsiege2::hit_shield;
using earthsiege2::random_state;
using earthsiege2::read_damage_table;
using earthsiege2::read_file;
using earthsiege2::recharge_shields;
using earthsiege2::resource_store;
using earthsiege2::shield_state;
namespace {
void vector_matches(binary_reader &f, std::vector<int16_t> const &v) {
  for(auto x : v) {
    if(x != f.integer<int16_t>()) {
      f.fail("damage array");
    }
  }
}
struct effects : damage_effects {
  std::vector<int16_t> components;
  void destroyed(size_t i, bool &) override {
    components.push_back(int16_t(i));
  }
};
auto shield(binary_reader &f)->shield_state {
  return {f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>(),
          f.integer<int16_t>()};
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original damage fixture"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "damage"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2DMG01") {
      f.fail("magic");
    }
    auto adds = f.integer<uint16_t>();
    for(size_t i{0}; i < adds; ++i) {
      auto current = f.integer<int16_t>();
      auto max = f.integer<int16_t>();
      auto incoming = f.integer<int16_t>();
      bool done = add_damage(current, max, incoming);
      auto expected = f.integer<int16_t>();
      auto left = f.integer<int16_t>();
      bool destroyed = f.integer<uint8_t>();
      if(current != expected || incoming != left || done != destroyed) {
        f.fail("damage write");
      }
    }
    auto tables = f.integer<uint16_t>();
    size_t readouts{0};
    size_t spills{0};
    size_t hits{0};
    for(size_t t{0}; t < tables; ++t) {
      auto name = f.take(f.integer<uint16_t>());
      std::string key{reinterpret_cast<char const *>(name.data()), name.size()};
      auto table = read_damage_table(resources.read(key));
      for(int mode{0}; mode < 5; ++mode) {
        component_health health{table};
        for(auto &x : health.main) {
          x = f.integer<int16_t>();
        }
        for(auto &x : health.internals) {
          x = f.integer<int16_t>();
        }
        for(size_t i{0}; i < table.pieces.size(); ++i) {
          auto pct = f.integer<uint16_t>();
          auto max = f.integer<int32_t>();
          bool full = f.integer<uint8_t>();
          if(health.percent(table, i) != pct || health.maximum(table, i) != max ||
             health.fully_destroyed(table, i) != full) {
            f.fail(key + " readout " + std::to_string(i));
          }
          ++readouts;
        }
      }
      auto ns = f.integer<uint16_t>();
      for(size_t j{0}; j < ns; ++j) {
        auto index = f.integer<int16_t>();
        auto amount = f.integer<int16_t>();
        bool expected = f.integer<uint8_t>();
        component_health health{table};
        random_state random;
        if(health.spill(table, index, amount, random) != expected) {
          f.fail(key + " spill result");
        }
        vector_matches(f, health.internals);
        earthsiege2::fixture::random_matches(f, random);
        ++spills;
      }
      component_health health{table};
      random_state random;
      auto nh = f.integer<uint16_t>();
      for(size_t j{0}; j < nh; ++j) {
        auto index = f.integer<int16_t>();
        auto amount = f.integer<int16_t>();
        bool expected = f.integer<uint8_t>();
        effects e;
        if(health.apply(table, index, amount, random, e) != expected) {
          f.fail(key + " cascade result");
        }
        vector_matches(f, health.main);
        vector_matches(f, health.internals);
        vector_matches(f, health.active);
        auto count = f.integer<uint16_t>();
        if(e.components.size() != count) {
          f.fail(key + " effects count");
        }
        vector_matches(f, e.components);
        earthsiege2::fixture::random_matches(f, random);
        ++hits;
      }
    }
    auto shields = f.integer<uint16_t>();
    for(size_t i{0}; i < shields; ++i) {
      auto kind = f.integer<uint8_t>();
      auto s = shield(f);
      auto amount = f.integer<int16_t>();
      auto expected = shield(f);
      auto value = f.integer<int16_t>();
      auto actual = kind ? hit_shield(s, kind == 2, amount) : recharge_shields(s, amount);
      if(s != expected || value != actual) {
        f.fail("shield case " + std::to_string(i));
      }
    }
    f.require_end();
    std::cout << adds << " original damage writes, " << readouts << " readouts, " << spills
              << " internal spills, " << hits << " cascaded hits and " << shields
              << " shield transitions match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/herc_health.h"
#include "support/combat_fixture.h"
using earthsiege2::behaviour;
using earthsiege2::behaviour_family;
using earthsiege2::binary_reader;
using earthsiege2::damage_herc;
using earthsiege2::fit_weapon_damage;
using earthsiege2::herc_damage_context;
using earthsiege2::herc_damage_effects;
using earthsiege2::herc_health_state;
using earthsiege2::herc_state;
using earthsiege2::random_state;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_damage_table;
using earthsiege2::read_file;
using earthsiege2::read_weapon_templates;
using earthsiege2::resource_store;
using earthsiege2::shield_state;
namespace {
struct effects : herc_damage_effects {
  std::vector<std::vector<int16_t>> events;
  std::vector<int16_t> components;
  behaviour ai;
  uint16_t jitter{0};
  int holders{3};
  void destroyed(size_t i, bool &) override {
    components.push_back(int16_t(i));
  }
  void message(int id) override {
    events.push_back({0, int16_t(id)});
  }
  void weapon(size_t i, int16_t before, int16_t after) override {
    events.push_back({1, int16_t(i), before, after});
  }
  void remove_shadow(size_t i) override {
    events.push_back({2, int16_t(i)});
  }
  void credit(int, bool stopped, bool dead) override {
    events.push_back({3, int16_t(stopped), int16_t(dead)});
  }
  void report(bool dead) override {
    events.push_back({4, int16_t(dead)});
  }
  void action() override {
    events.push_back({5});
  }
  void install(herc_state state) override {
    ai.install(behaviour_family::herc, int16_t(state), jitter);
  }
  void release_target(int) override {
    --holders;
  }
  void pump() override {
    events.push_back({6});
  }
};
void load(binary_reader &f, std::vector<int16_t> &v) {
  for(auto &x : v) {
    x = f.integer<int16_t>();
  }
}
void check(binary_reader &f, std::vector<int16_t> const &v, std::string const &label) {
  for(auto x : v) {
    if(x != f.integer<int16_t>()) {
      f.fail(label + " health array");
    }
  }
}
auto shield(binary_reader &f)->shield_state {
  return {f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>(),
          f.integer<int16_t>()};
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original HERC health fixture"};
    }
    resource_store resources{argv[1]};
    auto weapons = read_weapon_templates(resources.read("dat/weapons.dat"));
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "HERC health"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2HLT01") {
      f.fail("magic");
    }
    auto models = f.integer<uint16_t>();
    size_t hits{0};
    size_t events{0};
    size_t pieces{0};
    for(size_t m{0}; m < models; ++m) {
      auto key = f.take(f.integer<uint8_t>());
      std::string stem{reinterpret_cast<char const *>(key.data()), key.size()};
      auto profile = read_chassis_profile(resources.read("dat/" + stem + ".dat"));
      auto table = read_damage_table(resources.read("dmg/" + stem + ".dmg"));
      auto mounts = f.integer<uint8_t>();
      for(size_t i{0}; i < mounts; ++i) {
        auto slot = f.integer<int16_t>();
        auto weapon = f.integer<int16_t>();
        fit_weapon_damage(table, slot, weapons.at(weapon));
      }
      auto count = f.integer<uint16_t>();
      for(size_t i{0}; i < count; ++i) {
        herc_health_state h{table};
        herc_damage_context c;
        load(f, h.components.main);
        load(f, h.components.internals);
        load(f, h.components.active);
        c.mounts.resize(mounts);
        load(f, c.mounts);
        auto pod = f.integer<int16_t>();
        if(pod >= 0) {
          c.shield_pod = pod;
        }
        h.shields = shield(f);
        h.shadow_count = f.integer<uint8_t>();
        h.shadows.resize(4);
        for(int j{0}; j < h.shadow_count; ++j) {
          h.shadows[j] = f.integer<uint8_t>();
        }
        for(auto *v : {&c.player, &c.invulnerable, &c.action, &c.attacker_player, &c.selected}) {
          *v = f.integer<uint8_t>();
        }
        h.target = f.integer<uint8_t>() ? 1 : -1;
        for(auto *v : {&h.immobile, &h.destroyed, &h.leg_damage, &h.structural, &h.engine_damage,
                       &h.engine_critical, &h.radar}) {
          *v = f.integer<uint8_t>();
        }
        h.state = herc_state(f.integer<int16_t>());
        auto index = f.integer<int16_t>();
        auto amount = f.integer<int16_t>();
        int attacker = f.integer<uint8_t>() ? 2 : -1;
        h.position = {100, 200, 300};
        effects e;
        e.install(h.state);
        random_state random;
        damage_herc(h, table, profile, c, index, amount, attacker, random, e);
        auto label = stem + " case " + std::to_string(i);
        check(f, h.components.main, label);
        check(f, h.components.internals, label);
        check(f, h.components.active, label);
        for(bool v : {h.immobile, h.destroyed, h.leg_damage, h.structural, h.engine_damage, h.engine_critical,
                      h.radar, h.changed, h.hidden}) {
          if(v != bool(f.integer<uint8_t>())) {
            f.fail(label + " flags");
          }
        }
        bool target = f.integer<uint8_t>();
        auto holders = f.integer<int16_t>();
        auto state = f.integer<int16_t>();
        auto shields = shield(f);
        auto shadows = f.integer<int16_t>();
        if(target != (h.target != -1) || e.holders != holders || int16_t(h.state) != state ||
           e.ai.index != state || h.shields != shields || h.shadow_count != shadows) {
          f.fail(label + " consequences");
        }
        for(auto v : h.shadows) {
          if(v != bool(f.integer<uint8_t>())) {
            f.fail(label + " shadows");
          }
        }
        for(auto v : h.position) {
          if(v != f.integer<int32_t>()) {
            f.fail(label + " position");
          }
        }
        auto n = f.integer<uint16_t>();
        if(e.events.size() != n) {
          f.fail(label + " event count");
        }
        for(size_t j{0}; j < n; ++j) {
          auto kind = f.integer<uint8_t>();
          auto args = f.integer<uint8_t>();
          std::vector<int16_t> expected{kind};
          for(int k{0}; k < args; ++k) {
            expected.push_back(f.integer<int16_t>());
          }
          if(e.events[j] != expected) {
            f.fail(label + " event " + std::to_string(j));
          }
        }
        events += n;
        n = f.integer<uint16_t>();
        if(n != e.components.size()) {
          f.fail(label + " destruction count");
        }
        check(f, e.components, label);
        pieces += n;
        earthsiege2::fixture::random_matches(f, random);
        if(e.jitter != f.integer<uint16_t>()) {
          f.fail(label + " state-install jitter");
        }
        ++hits;
      }
    }
    f.require_end();
    std::cout << hits << " original HERC damage endpoints, " << events << " ordered effects and " << pieces
              << " component destructions match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

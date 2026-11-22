#include <cstdlib>
#include <iostream>
#include "simulation/herc_combat.h"
#include "simulation/herc_model.h"
#include "support/native_fixture.h"
namespace fixture = earthsiege2::fixture;
using earthsiege2::binary_reader;
using earthsiege2::combat_catalog;
using earthsiege2::component_health;
using earthsiege2::fit_weapon_damage;
using earthsiege2::herc_combat;
using earthsiege2::herc_damage_effects;
using earthsiege2::herc_model;
using earthsiege2::herc_state;
using earthsiege2::model_rig;
using earthsiege2::random_state;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_file;
using earthsiege2::resource_store;
using earthsiege2::scene_actor;
namespace {
struct events : herc_damage_effects {
  void destroyed(size_t, bool &) override {}
  void message(int) override {}
  void weapon(size_t, int16_t, int16_t) override {}
  void remove_shadow(size_t) override {}
  void credit(int, bool, bool) override {}
  void report(bool) override {}
  void action() override {}
  void install(herc_state) override {}
  void release_target(int) override {}
  void pump() override {}
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original initial-health fixture"};
    }
    resource_store resources{argv[1]};
    combat_catalog catalog{resources};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "initial health"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2IHL01") {
      f.fail("magic");
    }
    auto models = f.integer<uint16_t>();
    size_t squad_cases{0};
    size_t start_cases{0};
    std::array<std::string, 7> banks{"light", "medium", "heavy", "enemy", "apocatex", "razortex", "newhercs"};
    for(size_t i{0}; i < models; ++i) {
      auto name = f.take(f.integer<uint8_t>());
      std::string stem{reinterpret_cast<char const *>(name.data()), name.size()};
      auto profile = read_chassis_profile(resources.read("dat/" + stem + ".dat"));
      herc_model model{resources, stem, "dba/" + banks.at(profile.texture_group) + ".dba"};
      model_rig rig{&model.root(), &model.instance(), &model.profile()};
      scene_actor actor;
      actor.model = "dts/" + stem + ".dts";
      actor.position = {100, 200, 300};
      auto count = f.integer<uint16_t>();
      for(size_t j{0}; j < count; ++j) {
        herc_combat a{resources, catalog, actor, rig};
        // The native restoration capture supplies this explicitly fitted table.
        for(int16_t slot{0}; slot < 10; ++slot) {
          fit_weapon_damage(a.table, slot, catalog.weapons.at(1 + slot));
        }
        a.health.components = component_health{a.table};
        std::array<int16_t, 33> condition;
        for(auto &v : condition) {
          v = f.integer<int16_t>();
        }
        a.squad_condition(condition);
        fixture::native_capture check{f, stem + " squad " + std::to_string(j)};
        for(auto const *array :
            {&a.health.components.main, &a.health.components.internals, &a.health.components.active}) {
          for(auto value : *array) {
            check.check(value, f.integer<int16_t>(), "health");
          }
        }
        ++squad_cases;
      }
      count = f.integer<uint16_t>();
      for(size_t j{0}; j < count; ++j) {
        herc_combat a{resources, catalog, actor, rig};
        random_state random;
        events events;
        auto condition = f.integer<int16_t>();
        a.starting_condition(condition, {}, random, events);
        fixture::native_capture check{f, stem + " condition " + std::to_string(condition)};
        auto const &h{a.health};
        for(auto const *array : {&h.components.main, &h.components.internals, &h.components.active}) {
          for(auto value : *array) {
            check.check(value, f.integer<int16_t>(), "health");
          }
        }
        for(auto value : {h.immobile, h.destroyed, h.leg_damage, h.structural, h.engine_damage,
                          h.engine_critical, h.radar, h.changed, h.hidden}) {
          check.check(value, bool(f.integer<uint8_t>()), "health flag");
        }
        check.check(int16_t(h.state), f.integer<int16_t>(), "behaviour");
        for(auto value :
            {h.shields.front, h.shields.rear, h.shields.balance, h.shields.capacity, h.shields.original}) {
          check.check(value, f.integer<int16_t>(), "shield");
        }
        check.check(a.collapsed, bool(f.integer<uint8_t>()), "collapsed");
        check.check(a.no_salvage, bool(f.integer<uint8_t>()), "no salvage");
        fixture::random_matches(f, random);
        ++start_cases;
      }
    }
    f.require_end();
    std::cout << squad_cases << " original squad restorations and " << start_cases
              << " damaged HERC spawns match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

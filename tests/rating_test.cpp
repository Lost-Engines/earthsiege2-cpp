#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/herc_combat.h"
#include "support/native_fixture.h"
using earthsiege2::binary_reader;
using earthsiege2::combat_catalog;
using earthsiege2::herc_combat;
using earthsiege2::model_instance;
using earthsiege2::model_rig;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_file;
using earthsiege2::read_hardpoints;
using earthsiege2::read_model;
using earthsiege2::resource_store;
using earthsiege2::scene_actor;
using earthsiege2::shape_part;
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and rating fixture"};
    }
    resource_store resources{argv[1]};
    combat_catalog catalog{resources};
    auto bytes = read_file(argv[2]);
    binary_reader f{bytes};
    f.take(8);
    size_t total{};
    auto profiles = f.integer<uint16_t>();
    for(unsigned i = 0; i < profiles; ++i) {
      auto name = f.take(f.integer<uint8_t>());
      std::string key{reinterpret_cast<char const *>(name.data()), name.size()};
      auto stem = key.substr(4, key.size() - 8);
      auto profile = read_chassis_profile(resources.read(key));
      auto model = read_model(resources.read("dts/" + stem + ".dts"));
      auto const &shape = std::get<shape_part>(model.roots[0].content);
      model_instance pose{shape};
      model_rig rig{&model.roots[0], &pose, &profile};
      auto mounts = read_hardpoints(resources.read("gl/" + stem + ".gl"));
      auto cases = f.integer<uint16_t>();
      for(unsigned j = 0; j < cases; ++j) {
        earthsiege2::fixture::native_capture check{f, key + " " + std::to_string(j)};
        auto count = f.integer<uint8_t>();
        check.check(count, mounts.size(), "mounts");
        scene_actor actor;
        actor.model = "dts/" + stem + ".dts";
        std::vector<std::pair<bool, int16_t>> values;
        for(unsigned k = 0; k < count; ++k) {
          auto weapon = f.integer<int16_t>();
          bool destroyed = f.integer<uint8_t>();
          auto rounds = f.integer<int16_t>();
          actor.weapons.push_back({mounts[k].slot, weapon, 100, 0});
          values.emplace_back(destroyed, rounds);
        }
        herc_combat h{resources, catalog, actor, rig};
        for(size_t k = 0; k < count; ++k) {
          h.weapons[k].destroyed = values[k].first;
          h.weapons[k].rounds = values[k].second;
        }
        for(auto &v : h.health.components.main) {
          v = f.integer<int16_t>();
        }
        for(auto &v : h.health.components.internals) {
          v = f.integer<int16_t>();
        }
        check.check(h.combat_rating(), f.integer<int16_t>(), "rating");
        ++total;
      }
    }
    f.require_end();
    std::cout << total << " original combat ratings match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

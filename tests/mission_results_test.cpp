#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include "simulation/mission_results.h"
using earthsiege2::binary_reader;
using earthsiege2::collect_mission_results;
using earthsiege2::component_health;
using earthsiege2::damage_table;
using earthsiege2::read_damage_table;
using earthsiege2::read_file;
using earthsiege2::result_actor;
using earthsiege2::write_results;
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original results fixture"};
    }
    auto data = read_file(argv[1]);
    binary_reader f{data};
    auto magic = f.take(8);
    if(std::string(magic.begin(), magic.end()) != "ES2RES01") {
      throw std::runtime_error{"wrong fixture"};
    }
    auto blob{[&]{return f.take(f.integer<uint32_t>());}};
    auto count = f.integer<uint32_t>();
    for(unsigned c{0}; c < count; ++c) {
      auto name = blob();
      std::string label(name.begin(), name.end());
      bool met = f.integer<uint8_t>();
      bool clear = f.integer<uint8_t>();
      auto reward = f.integer<int16_t>();
      auto total = f.integer<uint16_t>();
      auto members = f.integer<uint16_t>();
      std::vector<size_t> squad;
      for(unsigned i{0}; i < members; ++i) {
        squad.push_back(f.integer<uint16_t>());
      }
      std::vector<std::array<int16_t, 2>> prior(f.integer<uint16_t>());
      for(auto &pair : prior) {
        for(auto &v : pair) {
          v = f.integer<int16_t>();
        }
      }
      std::vector<damage_table> tables;
      tables.reserve(total);
      std::vector<std::unique_ptr<component_health>> health;
      std::vector<result_actor> actors;
      for(unsigned i{0}; i < total; ++i) {
        tables.push_back(read_damage_table(blob()));
        health.push_back(std::make_unique<component_health>(tables.back()));
        auto &h{*health.back()};
        result_actor a;
        a.health = &h;
        a.table = &tables.back();
        a.salvage_scale = f.integer<int16_t>();
        a.side = f.integer<int16_t>();
        a.destroyed = f.integer<uint8_t>();
        a.immobile = f.integer<uint8_t>();
        a.no_salvage = f.integer<uint8_t>();
        for(auto &v : a.kills) {
          v = f.integer<int16_t>();
        }
        for(auto *values : {&h.main, &h.internals, &h.active}) {
          for(auto &v : *values) {
            v = f.integer<int16_t>();
          }
        }
        a.mounts.resize(f.integer<uint16_t>());
        for(auto &m : a.mounts) {
          m.weapon = f.integer<int16_t>();
          m.slot = f.integer<uint8_t>();
        }
        actors.push_back(std::move(a));
      }
      auto results = collect_mission_results(met && clear, int16_t(reward + met), actors, 0, squad, prior);
      auto expected = blob();
      auto actual = write_results(results);
      if(!std::ranges::equal(actual, expected)) {
        auto [a, b] = std::ranges::mismatch(actual, expected);
        throw std::runtime_error{label + " differs at result byte " + std::to_string(a - actual.begin())};
      }
      auto flags = blob();
      binary_reader flags_file{flags};
      for(int i{0}; i < 1000; ++i) {
        if(flags_file.integer<int16_t>() != (i == 20 ? reward + met : i == 999 ? -1234 : 0)) {
          throw std::runtime_error{label + " fixture objective flags differ"};
        }
      }
      flags_file.require_end();
    }
    f.require_end();
    std::cout << count << " complete original mission result files match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

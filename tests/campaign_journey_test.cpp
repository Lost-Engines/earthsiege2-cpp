#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "campaign/debrief.h"
#include "campaign/practice.h"
using earthsiege2::binary_reader;
using earthsiege2::bytes;
using earthsiege2::campaign_catalog;
using earthsiege2::campaign_economy;
using earthsiege2::export_squad;
using earthsiege2::load_career_mission;
using earthsiege2::practice_options;
using earthsiege2::process_debrief;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_results;
using earthsiege2::resource_store;
using earthsiege2::saved_game;
using earthsiege2::start_career;
using earthsiege2::start_practice;
using earthsiege2::write_mission_script;
using earthsiege2::write_save;
using earthsiege2::write_squad;
namespace {
auto blob(binary_reader &f)->bytes {
  return f.take(f.integer<uint32_t>());
}
void identical(bytes actual, bytes expected, std::string const &label) {
  auto [a, b]{std::ranges::mismatch(actual, expected)};
  if(a == actual.end() && b == expected.end()) {
    return;
  }
  std::ofstream out{"journey-actual.bin", std::ios::binary};
  out.write(reinterpret_cast<char const *>(actual.data()), actual.size());
  std::ofstream ref{"journey-expected.bin", std::ios::binary};
  ref.write(reinterpret_cast<char const *>(expected.data()), expected.size());
  throw std::runtime_error{label + " differs at byte " + std::to_string(a - actual.begin())};
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected data and journey fixtures"};
    }
    resource_store resources{argv[1]};
    campaign_catalog catalog{resources};
    campaign_economy economy{resources, catalog};
    auto data{read_file(argv[2])};
    binary_reader f{data};
    auto journeys{f.integer<uint32_t>()};
    unsigned missions{0};
    for(unsigned j{0}; j < journeys; ++j) {
      random_state random;
      auto g{start_career(catalog, "REFERENCE", 0, random)};
      auto count{f.integer<uint32_t>()};
      for(unsigned m{0}; m < count; ++m) {
        auto mission{load_career_mission(resources, catalog, g, random)};
        if(g.player.bay < 0) {
          g.player.bay = 0;
        }
        auto label{std::to_string(j) + "/" + std::to_string(m)};
        identical(write_mission_script(mission.script), blob(f), label + " compiled mission");
        auto results{read_results(blob(f), export_squad(g).members.size())};
        auto expected{blob(f)};
        process_debrief(resources, catalog, economy, g, results, true, 0, false, random);
        identical(write_save(g), expected, label + " campaign state");
        ++missions;
      }
    }
    random_state random;
    saved_game g;
    for(size_t i{0}; i < 9; ++i) {
      g.availability[i] = catalog.chassis[i][7];
    }
    auto training{f.integer<uint32_t>()};
    for(unsigned i{0}; i < training; ++i) {
      practice_options p;
      for(auto v : {&p.mission, &p.chassis, &p.skill, &p.night, &p.unlimited, &p.invulnerable}) {
        *v = f.integer<int16_t>();
      }
      auto expected{blob(f)};
      auto script{blob(f)};
      auto squad{blob(f)};
      auto compiled{start_practice(resources, catalog, g, random, p)};
      identical(write_save(g), expected, "practice " + std::to_string(i) + " state");
      identical(write_mission_script(compiled.script), script, "practice script");
      identical(write_squad(export_squad(g)), squad, "practice squad");
    }
    f.require_end();
    std::cout << missions << " consecutive campaign missions and " << training
              << " practice/demo launches match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

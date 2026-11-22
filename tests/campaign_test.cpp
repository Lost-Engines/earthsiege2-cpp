#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "campaign/career.h"
using earthsiege2::binary_reader;
using earthsiege2::bytes;
using earthsiege2::campaign_catalog;
using earthsiege2::export_squad;
using earthsiege2::load_career_mission;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_save;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::restore_stock_order;
using earthsiege2::start_career;
using earthsiege2::write_mission_script;
using earthsiege2::write_mission_text;
using earthsiege2::write_save;
using earthsiege2::write_squad;
namespace {
auto block(binary_reader &f)->bytes {
  return f.take(f.integer<uint32_t>());
}
void identical(bytes actual, bytes expected, std::string const &label) {
  auto [a, b]{std::ranges::mismatch(actual, expected)};
  if(a == actual.end() && b == expected.end()) return;
  std::ofstream out{"campaign-actual.bin", std::ios::binary};
  out.write(reinterpret_cast<char const *>(actual.data()), actual.size());
  std::ofstream ref{"campaign-expected.bin", std::ios::binary};
  ref.write(reinterpret_cast<char const *>(expected.data()), expected.size());
  throw std::runtime_error{label + " differs at byte " + std::to_string(a - actual.begin()) + " (" + std::to_string(actual.size()) + " vs " + std::to_string(expected.size()) + ")"};
}
}
int main(int argc, char **argv) {
  try {
    if(argc != 3) throw std::runtime_error{"expected game data and campaign fixture"};
    resource_store resources{argv[1]};
    campaign_catalog catalog{resources};
    auto bytes{read_file(argv[2])};
    binary_reader f{bytes, "campaign fixture"};
    auto cases{f.integer<uint32_t>()};
    for(unsigned i{0}; i < cases; ++i) {
      auto seed{f.integer<int16_t>()};
      auto skill{f.integer<int16_t>()};
      auto before{block(f)};
      auto after{block(f)};
      auto script{block(f)};
      auto text{block(f)};
      auto squad{block(f)};
      random_state random{seed};
      auto game{start_career(catalog, "REFERENCE", skill, random)};
      identical(write_save(read_save(before)), before, "original save round trip");
      identical(write_save(game), before, "new career " + std::to_string(seed) + "/" + std::to_string(skill));
      auto mission{load_career_mission(resources, catalog, game, random)};
      identical(write_save(game), after, "mission preparation save");
      identical(write_mission_script(mission.script), script, "campaign compiled script");
      identical(write_mission_text(mission.text), text, "campaign briefing");
      identical(write_squad(export_squad(game)), squad, "campaign player handoff");
    }
    auto saves{f.integer<uint32_t>()};
    for(unsigned i{0}; i < saves; ++i) {
      auto input{block(f)};
      auto output{block(f)};
      auto game{read_save(input)};
      identical(write_save(game), input, "stock and stale-tail round trip");
      restore_stock_order(game);
      identical(write_save(game), output, "original stock restoration order");
    }
    auto exports{f.integer<uint32_t>()};
    for(unsigned i{0}; i < exports; ++i) {
      auto input{block(f)};
      auto output{block(f)};
      auto game{read_save(input)};
      identical(write_squad(export_squad(game)), output, "sparse squad export");
    }
    auto demos{f.integer<uint32_t>()};
    for(unsigned i{0}; i < demos; ++i) {
      auto original{block(f)};
      identical(write_squad(read_squad(original)), original, "original demo squad");
    }
    f.require_end();
    std::cout << cases << " original career starts, " << saves << " save restorations and " << exports << " squad exports match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

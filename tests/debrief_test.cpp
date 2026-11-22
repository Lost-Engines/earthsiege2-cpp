#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "campaign/debrief.h"
using earthsiege2::binary_reader;
using earthsiege2::bytes;
using earthsiege2::campaign_catalog;
using earthsiege2::campaign_economy;
using earthsiege2::process_debrief;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_results;
using earthsiege2::read_save;
using earthsiege2::resource_store;
using earthsiege2::restore_stock_order;
using earthsiege2::write_results;
using earthsiege2::write_save;
namespace {
auto blob(binary_reader &f)->bytes {
  return f.take(f.integer<uint32_t>());
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected game data and debrief fixtures"};
    }
    resource_store resources{argv[1]};
    campaign_catalog catalog{resources};
    campaign_economy economy{resources, catalog};
    auto data{read_file(argv[2])};
    binary_reader f{data, "native debriefs"};
    auto count{f.integer<uint32_t>()};
    for(unsigned i{0}; i < count; ++i) {
      binary_reader label{blob(f)};
      auto name{label.cstring()};
      auto campaign{f.integer<int16_t>()};
      auto repair{f.integer<int16_t>()};
      auto manual{f.integer<int16_t>()};
      auto g{read_save(blob(f))};
      restore_stock_order(g);
      for(auto &v : g.flags) {
        v = f.integer<int16_t>();
      }
      auto raw_results{blob(f)};
      auto expected{blob(f)};
      auto results{read_results(raw_results, g.strength)};
      if(write_results(results) != std::vector<uint8_t>{std::from_range, raw_results}) {
        throw std::runtime_error{"results round trip differs"};
      }
      auto rng_bytes{f.take(114)};
      random_state random;
      process_debrief(resources, catalog, economy, g, results, campaign, repair, manual, random);
      g.trailing_data.clear();
      auto actual{write_save(g)};
      auto [a, b]{std::ranges::mismatch(actual, expected)};
      if(a != actual.end() || b != expected.end()) {
        std::ofstream out{"debrief-actual.bin", std::ios::binary};
        out.write(reinterpret_cast<char const *>(actual.data()), actual.size());
        std::ofstream ref{"debrief-expected.bin", std::ios::binary};
        ref.write(reinterpret_cast<char const *>(expected.data()), expected.size());
        throw std::runtime_error{name + " differs at save byte " + std::to_string(a - actual.begin())};
      }
      binary_reader r{rng_bytes};
      auto const &state{random.snapshot()};
      for(auto v : state.words) {
        if(v != r.integer<uint16_t>()) {
          throw std::runtime_error{name + " RNG words differ"};
        }
      }
      if(state.first != r.integer<uint8_t>() || state.second != r.integer<uint8_t>()) {
        throw std::runtime_error{name + " RNG cursors differ"};
      }
    }
    f.require_end();
    std::cout << count << " complete original debriefs and final random states match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

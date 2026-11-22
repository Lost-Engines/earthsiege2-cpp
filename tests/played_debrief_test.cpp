#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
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
using earthsiege2::write_save;
namespace {
auto blob(binary_reader &f)->bytes {
  return f.take(f.integer<uint32_t>());
}
auto random_capture(binary_reader &f)->random_state::state {
  random_state::state s;
  for(auto &word : s.words) {
    word = f.integer<uint16_t>();
  }
  s.first = f.integer<uint8_t>();
  s.second = f.integer<uint8_t>();
  return s;
}
} // anonymous namespace
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"expected resources and played debrief fixture"};
  }
  resource_store resources{argv[1]};
  campaign_catalog catalog{resources};
  campaign_economy economy{resources, catalog};
  auto raw = read_file(argv[2]);
  binary_reader f{raw, "original played debriefs"};
  auto magic = f.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), magic.size()} != "ES2POST2") {
    f.fail("magic");
  }
  auto count = f.integer<uint32_t>();
  for(uint32_t i = 0; i < count; ++i) {
    auto label = blob(f);
    std::string name{reinterpret_cast<char const *>(label.data()), label.size()};
    // This is the still-live shell state that launched the battle. No save-load
    // cycle or stock-list reversal occurs between launch and debrief.
    bool campaign = f.integer<uint8_t>() != 0;
    auto game = read_save(blob(f));
    random_state random{random_capture(f)};
    for(auto &flag : game.flags) {
      flag = f.integer<int16_t>();
    }
    auto results = read_results(blob(f), game.strength);
    auto expected = blob(f);
    auto expected_random = random_capture(f);
    process_debrief(resources, catalog, economy, game, results, campaign, 0, false, random);
    game.trailing_data.clear();
    auto actual = write_save(game);
    auto [a, b] = std::ranges::mismatch(actual, expected);
    if(a != actual.end() || b != expected.end()) {
      std::ofstream out{"played-debrief-actual.bin", std::ios::binary};
      out.write(reinterpret_cast<char const *>(actual.data()), actual.size());
      std::ofstream ref{"played-debrief-expected.bin", std::ios::binary};
      ref.write(reinterpret_cast<char const *>(expected.data()), expected.size());
      f.fail(name + " save differs at byte " + std::to_string(a - actual.begin()));
    }
    auto const &s = random.snapshot();
    if(s.words != expected_random.words || s.first != expected_random.first || s.second != expected_random.second) {
      f.fail(name + " random state differs");
    }
  }
  f.require_end();
  std::cout << count << " actual battle outcomes match original shell saves and RNG\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

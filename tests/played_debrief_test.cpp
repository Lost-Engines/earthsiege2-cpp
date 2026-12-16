#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>
#include "campaign/crew.h"
#include "campaign/debrief.h"
using earthsiege2::assign_pilot_bay;
using earthsiege2::binary_reader;
using earthsiege2::bytes;
using earthsiege2::campaign_catalog;
using earthsiege2::campaign_economy;
using earthsiege2::export_squad;
using earthsiege2::load_career_mission;
using earthsiege2::process_debrief;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_results;
using earthsiege2::read_save;
using earthsiege2::resource_store;
using earthsiege2::saved_game;
using earthsiege2::write_mission_script;
using earthsiege2::write_save;
using earthsiege2::write_squad;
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
struct career_state {
  saved_game game;
  random_state random;
};
auto same_random(random_state::state const &a, random_state::state const &b)->bool {
  return a.words == b.words && a.first == b.first && a.second == b.second;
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
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), magic.size()} != "ES2POST3") {
    f.fail("magic");
  }
  auto count = f.integer<uint32_t>();
  std::vector<career_state> outcomes;
  unsigned transitions{0};
  for(uint32_t i{0}; i < count; ++i) {
    auto label = blob(f);
    std::string name{reinterpret_cast<char const *>(label.data()), label.size()};
    // This is the still-live shell state that launched the battle. No save-load
    // cycle or stock-list reversal occurs between launch and debrief.
    bool campaign = f.integer<uint8_t>() != 0;
    auto repair = f.integer<uint8_t>();
    auto parent = f.integer<int32_t>();
    if(parent < -1 || parent >= int(i) || (parent >= 0 && !campaign)) {
      f.fail(name + " invalid previous debrief");
    }
    // Copy the earlier result so two routes can branch from the same save.
    career_state state;
    auto &[game, random] = state;
    if(parent < 0) {
      game = read_save(blob(f));
      random = random_state{random_capture(f)};
    } else {
      state = outcomes.at(parent);
      auto mission = load_career_mission(resources, catalog, game, random);
      auto actions = f.integer<uint16_t>();
      for(int j{0}; j < actions; ++j) {
        auto kind = f.integer<uint8_t>();
        auto slot = f.integer<int16_t>();
        auto value = f.integer<int16_t>();
        if(kind == 0) {
          assign_pilot_bay(game, slot, value);
        } else if(kind == 1) {
          economy.fit_weapon(game, game.player.bay, slot, value);
        } else {
          f.fail(name + " unknown hangar action");
        }
      }
      if(!std::ranges::equal(write_mission_script(mission.script), blob(f))) {
        f.fail(name + " compiled mission differs");
      }
      if(!std::ranges::equal(write_squad(export_squad(game)), blob(f))) {
        f.fail(name + " squad differs");
      }
      auto flags = blob(f);
      binary_reader launch{flags, "launch flags"};
      for(auto flag : game.flags) {
        if(flag != launch.integer<int16_t>()) {
          f.fail(name + " launch flags differ");
        }
      }
      launch.require_end();
      if(!std::ranges::equal(write_save(game), blob(f)) || !same_random(random.snapshot(), random_capture(f))) {
        f.fail(name + " shell state at launch differs");
      }
      ++transitions;
    }
    for(auto &flag : game.flags) {
      flag = f.integer<int16_t>();
    }
    auto results = read_results(blob(f), game.strength);
    auto expected = blob(f);
    auto expected_random = random_capture(f);
    process_debrief(resources, catalog, economy, game, results, campaign, repair, false, random);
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
    if(!same_random(random.snapshot(), expected_random)) {
      f.fail(name + " random state differs");
    }
    outcomes.push_back(std::move(state));
  }
  f.require_end();
  std::cout << transitions << " launches from earlier played debriefs match script, squad, flags, save and RNG\n";
  std::cout << count << " played debriefs match original shell saves and RNG\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

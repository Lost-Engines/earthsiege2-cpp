#include "support/combat_fixture.h"
#include <iostream>
using namespace earthsiege2;
int main(int argc, char **argv) {
  try {
    if(argc != 2)
      throw std::runtime_error{"expected original targeting fixture"};
    auto raw = read_file(argv[1]);
    binary_reader f{raw, "targeting"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2TGT01")
      f.fail("magic");
    auto count = f.integer<uint32_t>();
    size_t gates{}, cycles{}, ranks{}, scores{};
    for(uint32_t i = 0; i < count; ++i) {
      auto kind = f.integer<uint8_t>();
      std::vector<combatant> units;
      auto n = f.integer<uint16_t>();
      for(size_t j = 0; j < n; ++j)
        units.push_back(fixture::combat_unit(f));
      bool short_range = f.integer<uint8_t>();
      auto objective = f.integer<int16_t>(), selected = f.integer<int16_t>();
      bool spectator = f.integer<uint8_t>();
      auto const &a = units[0];
      if(kind == 0) {
        auto mask = f.integer<int16_t>();
        auto const &b = units[1];
        std::array<bool, 4> result{known_contact(a, b), player_targetable(a, b, short_range),
                                   ai_targetable(a, b, mask, objective, selected),
                                   forward_target(a, b, spectator)};
        for(size_t j = 0; j < 4; ++j)
          if(result[j] != bool(f.integer<uint8_t>()))
            f.fail("case " + std::to_string(i) + " gate " + std::to_string(j));
        gates += 4;
      } else if(kind == 1) {
        auto nearest = f.integer<int16_t>();
        if(nearest_player_target(units, a, short_range) != nearest)
          f.fail("nearest target case " + std::to_string(i));
        auto old_head = -1;
        int selection = nearest;
        auto presses = f.integer<uint8_t>();
        for(size_t j = 0; j < presses; ++j) {
          auto expected = f.integer<int16_t>();
          std::vector<int> list(f.integer<uint8_t>());
          for(auto &x : list)
            x = f.integer<int16_t>();
          auto actual = player_shortlist(units, a, short_range);
          selection = cycle_target(actual, old_head, selection);
          if(actual != list || selection != expected)
            f.fail("cycle case " + std::to_string(i));
          old_head = actual.empty() ? -1 : actual[0];
          ++cycles;
        }
      } else {
        auto mask = f.integer<int16_t>(), limit = f.integer<int16_t>(), seed = f.integer<int16_t>(),
             winner = f.integer<int16_t>();
        std::vector<target_score> expected(f.integer<uint16_t>());
        for(auto &s : expected)
          s = {f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>()};
        random_state random{seed};
        auto actual = acquire_target(units, a, mask, limit, random, objective, selected);
        if(actual.winner != winner || actual.scores != expected)
          f.fail("AI acquisition case " + std::to_string(i));
        fixture::random_matches(f, random);
        ++ranks;
        scores += expected.size();
      }
    }
    f.require_end();
    std::cout << gates << " original sensor gates, " << cycles << " target cycles and " << ranks
              << " acquisitions (" << scores << " scores) match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

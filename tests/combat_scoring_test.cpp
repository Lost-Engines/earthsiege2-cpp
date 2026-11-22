#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/combat_scoring.h"
#include "simulation/fixed_math.h"
using earthsiege2::binary_reader;
using earthsiege2::combat_kind;
using earthsiege2::combatant;
using earthsiege2::credit_neutralisation;
using earthsiege2::kill_record;
using earthsiege2::read_file;
using earthsiege2::wrap_word;
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original scoring fixture"};
    }
    auto data = read_file(argv[1]);
    binary_reader f{data};
    auto magic = f.take(8);
    if(std::string(magic.begin(), magic.end()) != "ES2SCR01") {
      throw std::runtime_error{"wrong fixture"};
    }
    auto count = f.integer<uint32_t>();
    for(unsigned c{0}; c < count; ++c) {
      int attacker = f.integer<uint8_t>();
      int victim = f.integer<uint8_t>();
      bool stopped = f.integer<uint8_t>();
      kill_record score;
      score.scored = f.integer<uint8_t>();
      auto counter = f.integer<int16_t>();
      for(auto &v : score.kills) {
        v = f.integer<int16_t>();
      }
      std::array<combatant, 3> actors;
      for(int i{0}; i < 3; ++i) {
        auto &a{actors[i]};
        a.id = i;
        a.group = f.integer<int16_t>();
        a.side = f.integer<int16_t>();
        a.kind = combat_kind(f.integer<int16_t>());
        a.destroyed = f.integer<uint8_t>();
      }
      auto r = credit_neutralisation(score, actors[attacker], actors[victim], &actors[0], stopped);
      auto require{[&](bool value){
        if(!value) {
          throw std::runtime_error{"credit case " + std::to_string(c)};
        }
      }};
      for(auto value : score.kills) {
        require(value == f.integer<int16_t>());
      }
      require(score.scored == bool(f.integer<uint8_t>()));
      require(wrap_word(int(counter) + int(r.squadmate_downed)) == f.integer<int16_t>());
      std::vector<std::array<int16_t, 3>> messages;
      if(r.attacker_message >= 0) {
        messages.push_back({int16_t(attacker), int16_t(r.attacker_message), 0});
      }
      if(r.victim_message >= 0) {
        messages.push_back({int16_t(victim), int16_t(r.victim_message), 1});
      }
      require(messages.size() == f.integer<uint16_t>());
      for(auto const &message : messages) {
        for(auto value : message) {
          require(value == f.integer<int16_t>());
        }
      }
    }
    f.require_end();
    std::cout << count << " original credit decisions match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

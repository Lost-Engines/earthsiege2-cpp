#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "campaign/career.h"
using earthsiege2::advance_career;
using earthsiege2::binary_reader;
using earthsiege2::campaign_catalog;
using earthsiege2::grant_weapons;
using earthsiege2::pilot_record;
using earthsiege2::promote_pilot;
using earthsiege2::read_file;
using earthsiege2::resource_store;
using earthsiege2::saved_game;
using earthsiege2::unlock_chassis;
namespace {
void require(bool v, char const *s) {
  if(!v) throw std::runtime_error{s};
}
}
int main(int argc, char **argv) {
  try {
    if(argc != 3) throw std::runtime_error{"expected assets and native rule fixtures"};
    resource_store resources{argv[1]};
    campaign_catalog catalog{resources};
    auto data{read_file(argv[2])};
    binary_reader f{data, "campaign rules"};
    auto count{f.integer<uint32_t>()};
    unsigned decisions{count};
    for(unsigned i{0}; i < count; ++i) {
      saved_game g;
      g.career.stage = f.integer<int16_t>();
      g.career.mission = f.integer<int16_t>();
      auto win{f.integer<int16_t>()};
      auto stage{f.integer<int16_t>()};
      auto mission{f.integer<int16_t>()};
      auto state{f.integer<int16_t>()};
      auto out{advance_career(g, catalog, win)};
      require(g.career.stage == stage && g.career.mission == mission && out.state == state, "campaign advancement differs");
      require(out.transfer_bay == (state == 2 && stage == 1 && mission == 3 ? 4 : -1), "scripted Razor assignment differs");
      require(out.withdraw_chassis == (state == 2 && stage == 1 && mission == 6 ? 8 : -1), "scripted Razor return differs");
    }
    for(int kind{0}; kind < 2; ++kind) {
      count = f.integer<uint32_t>();
      decisions += count;
      for(unsigned i{0}; i < count; ++i) {
        auto id{f.integer<int16_t>()};
        auto unlocked{f.integer<int16_t>()};
        auto value{f.integer<int16_t>()};
        auto expected{f.integer<int16_t>()};
        saved_game g;
        g.availability.fill(1);
        for(auto &s : g.inventory) s.unlocked = 1;
        g.flags[900] = 123;
        int flag{999};
        if(!kind) {
          std::array<int, 9> constexpr flags{999, 60, 999, 999, 999, 999, 62, 61, 63};
          flag = flags[id];
          g.availability[id] = unlocked;
        } else {
          switch(id) {
          case 4:
            flag = 52;
            break;
          case 5:
            flag = 53;
            break;
          case 11:
            flag = 50;
            break;
          case 12:
            flag = 51;
            break;
          case 29:
            flag = 57;
            break;
          case 30:
            flag = 56;
            break;
          case 31:
            flag = 58;
            break;
          case 32:
            flag = 59;
            break;
          }
          g.inventory[id].unlocked = unlocked;
        }
        g.flags[flag] = value;
        auto expected_flags{g.flags};
        if(!unlocked && flag != 999) expected_flags[flag] = 0;
        if(!kind) {
          unlock_chassis(g);
          require(g.availability[id] == expected, "chassis unlock differs");
        } else {
          require(!grant_weapons(g), "unexpected reward");
          require(g.inventory[id].unlocked == expected, "weapon unlock differs");
        }
        require(g.flags == expected_flags, "unlock flag consumption differs");
      }
    }
    count = f.integer<uint32_t>();
    decisions += count;
    for(unsigned i{0}; i < count; ++i) {
      auto flag{f.integer<int16_t>()};
      auto value{f.integer<int16_t>()};
      auto weapon{f.integer<int16_t>()};
      auto granted{f.integer<int16_t>()};
      saved_game g;
      g.flags[flag] = value;
      auto flags{g.flags};
      auto out{grant_weapons(g)};
      if(flag <= 42) {
        require(out == granted, "unit grant count differs");
        require(g.inventory[weapon].units.size() == static_cast<size_t>(granted), "unit grant identity differs");
      } else {
        require(out == 0, "out-of-range original grant table was not guarded");
      }
      require(g.flags == flags, "unit grant counter cleared unexpectedly");
    }
    auto promotions{f.integer<uint32_t>()};
    for(unsigned i{0}; i < promotions; ++i) {
      pilot_record p;
      p.active = f.integer<int16_t>();
      p.position = f.integer<int16_t>();
      p.skill = f.integer<int16_t>();
      p.rank = f.integer<int16_t>();
      auto player{f.integer<int16_t>()};
      auto kills{f.integer<int16_t>()};
      p.missions = f.integer<int16_t>();
      auto skill{f.integer<int16_t>()};
      auto rank{f.integer<int16_t>()};
      p.career_herc_kills = kills / 2;
      p.career_flyer_kills = kills - kills / 2;
      promote_pilot(p, player);
      require(p.skill == skill && p.rank == rank, "pilot promotion differs");
    }
    f.require_end();
    std::cout << decisions << " campaign decision cases and " << promotions << " original promotions match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

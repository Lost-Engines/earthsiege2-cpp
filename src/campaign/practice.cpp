#include "practice.h"
#include <stdexcept>

namespace earthsiege2 {
auto start_practice(resource_store const &resources, campaign_catalog const &catalog, saved_game &g,
                    random_state &random, practice_options options)->mission_compilation {
  auto fresh{start_career(catalog, "TRAINEE", options.skill, random)};
  fresh.career = g.career;
  fresh.availability = g.availability;
  fresh.retained = g.retained;
  fresh.career.stage = 0;
  fresh.career.mission = options.mission;
  fresh.hangar = {};
  g = std::move(fresh);
  auto const &path{catalog.stages.at(0).missions.at(options.mission)};
  mission_compile_state state;
  state.random = random;
  for(int i{4}; i < 7; ++i) {
    state.flags[i] = state.random.bounded(12);
  }
  auto compiled{compile_mission(read_mission_source(resources.read(path, program::shell)),
                                resources.read(path.substr(0, path.size() - 4) + ".eng", program::shell),
                                state)};
  auto &h{compiled.script.header};
  h[0] = 1;
  h[5] = options.unlimited;
  h[6] = options.invulnerable;
  h[7] = options.skill;
  h[8] = 0;
  h[9] = options.night;
  auto const &group{compiled.script.table(mission_block::groups).at(0)};
  g.positions = 1;
  while(g.positions < 20 && group.at(25 + g.positions) != -1) {
    ++g.positions;
  }
  if(g.positions > 4) {
    throw std::runtime_error{"too many training squad members"};
  }
  auto mission_fit{[&](size_t slot){
    auto const &r{compiled.script.table(mission_block::hercs).at(group.at(25 + slot))};
    auto machine{catalog.practice_fits.at(r.at(20))};
    for(size_t i{0}; i < machine.mounts.size(); ++i) {
      machine.mounts[i].reset();
      if(r.at(21 + i)) {
        auto u{new_weapon_unit(r.at(21 + i))};
        u.ammunition = r.at(53 + i);
        machine.mounts[i] = u;
      }
    }
    return machine;
  }};
  g.hangar[0] = options.mission < 4 || options.mission >= 8 ? mission_fit(0)
                                                            : catalog.practice_fits.at(options.chassis);
  for(int i{0}; i < g.positions - 1; ++i) {
    g.hangar[i + 1] = mission_fit(i + 1);
    auto &p{g.roster.at(i * 12 + g.members[i])};
    p.bay = i + 1;
    // Preserve the original assignment order: its bay setter updates position
    // i before the new member receives position i+1. The final wingman remains
    // off strength, as in all captured original training handoffs.
    for(int s{0}; s < 3; ++s) {
      auto &previous{g.roster.at(s * 12 + g.members[s])};
      if(previous.position == i && previous.bay >= 0 && !previous.active) {
        previous.active = 1;
        ++g.strength;
      }
    }
    p.position = i + 1;
  }
  g.flags = state.flags;
  random = state.random;
  return compiled;
}
} // namespace earthsiege2

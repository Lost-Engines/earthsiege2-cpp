#include "debrief.h"
#include <algorithm>
#include <stdexcept>
#include "simulation/fixed_math.h"

namespace earthsiege2 {
namespace {
auto member_at(saved_game &g, int position)->std::pair<int, pilot_record *> {
  for(int s{0}; s < 3; ++s) {
    auto &p{g.roster.at(s * 12 + g.members[s])};
    if(p.position == position) {
      return {s, &p};
    }
  }
  return {-1, nullptr};
}
void replace_member(saved_game &g, int s) {
  g.members[s] = g.members[s + 3];
  g.members[s + 3] = (g.members[s + 3] + 1) % 12;
  auto &old{g.roster.at(s * 12 + g.members[s])};
  pilot_record next;
  next.roster = old.roster;
  next.name_index = old.name_index;
  next.name = old.name;
  next.skill = old.skill;
  next.rank = old.rank;
  old = std::move(next);
  --g.strength;
}
} // anonymous namespace
auto process_debrief(resource_store const &resources, campaign_catalog const &catalog,
                     campaign_economy const &economy, saved_game &g, mission_results const &results,
                     bool campaign, int repair_mode, bool manual_build, random_state &random)
->debrief_report {
  debrief_report report;
  g.salvage = wrap_long(static_cast<int64_t>(g.salvage) + results.salvage);
  if(campaign) {
    for(auto const &[id, condition] : results.recovered_weapons) {
      add_stock(g, new_weapon_unit(id, condition));
    }
  }
  g.flags[0] = results.outcome;
  size_t row{0};
  auto process{[&](pilot_record &p){
    auto const &r{results.machines.at(row++)};
    auto *h{p.bay >= 0 && p.bay < 8 && g.hangar[p.bay] ? &*g.hangar[p.bay] : nullptr};
    if(h) {
      h->condition = r.condition;
      for(size_t i{0}; i < h->mounts.size(); ++i) {
        if(h->mounts[i] && !h->condition[23 + i]) {
          h->mounts[i].reset();
          h->condition[23 + i] = 100;
        }
      }
      p.condition = h->condition[22];
    } else {
      p.condition = 100;
    }
    p.herc_kills = r.herc_kills;
    p.base_kills = r.base_kills;
    p.flyer_kills = r.flyer_kills;
    p.career_herc_kills = wrap_word(p.career_herc_kills + p.herc_kills);
    p.career_base_kills = wrap_word(p.career_base_kills + p.base_kills);
    p.career_flyer_kills = wrap_word(p.career_flyer_kills + p.flyer_kills);
    p.missions = wrap_word(p.missions + 1);
    if(h) {
      if(overall_condition(*h) < 30) {
        g.salvage = wrap_long(static_cast<int64_t>(g.salvage) + economy.scrap_hangar(g, p.bay));
        ++report.machines_scrapped;
      } else {
        h->condition[22] = 100;
      }
    }
  }};
  process(g.player);
  for(int position{1}; position < g.strength; ++position) {
    auto [s, p]{member_at(g, position)};
    if(p && p->active) {
      process(*p);
    }
  }
  if(!g.player.condition) {
    ++report.pilots_lost;
  } else {
    promote_pilot(g.player, true);
  }
  for(int position{1}; position < g.positions; ++position) {
    auto [s, p]{member_at(g, position)};
    if(!p || !p->active) {
      continue;
    }
    if(!p->condition) {
      ++report.pilots_lost;
      replace_member(g, s);
    } else {
      promote_pilot(*p, false);
    }
  }
  g.flags[9] = report.pilots_lost;
  if(!g.player.condition) {
    g.state = 3;
    return report;
  }
  g.flags[8] = report.machines_scrapped;
  if(!campaign) {
    return report;
  }
  report.weapon_build_cost = economy.deliver_queue(g);
  g.salvage = wrap_long(static_cast<int64_t>(g.salvage) - report.weapon_build_cost);
  auto budget{g.strength ? g.salvage / g.strength : 0};
  auto repair{[&](pilot_record const &p){
    if(p.bay >= 0 && p.bay < 8 && g.hangar[p.bay]) {
      auto cost{economy.auto_repair(*g.hangar[p.bay], budget)};
      g.salvage = wrap_long(static_cast<int64_t>(g.salvage) - cost);
      report.repair_cost += cost;
    }
  }};
  if(!repair_mode) {
    repair(g.player);
  }
  if(repair_mode != 2) {
    for(int position{1}; position < g.positions; ++position) {
      auto [s, p]{member_at(g, position)};
      if(p && p->active) {
        repair(*p);
      }
    }
  }
  economy.advance_builds(g);
  unlock_chassis(g);
  report.weapons_granted = grant_weapons(g);
  economy.refresh_queue(g, manual_build);
  auto const &path{catalog.stages.at(g.career.stage).missions.at(g.career.mission)};
  mission_compile_state state;
  state.flags = g.flags;
  state.random = random;
  report.narrative =
      compile_debrief(read_mission_source(resources.read(path, program::shell)),
                      resources.read(path.substr(0, path.size() - 4) + ".eng", program::shell), state);
  g.flags = state.flags;
  random = state.random;
  auto advance{advance_career(g, catalog, results.outcome != 0)};
  if(advance.transfer_bay >= 0) {
    g.player.bay = advance.transfer_bay;
  }
  if(advance.withdraw_chassis >= 0) {
    int bay{-1};
    for(size_t i{0}; i < g.hangar.size(); ++i) {
      if(g.hangar[i] && g.hangar[i]->type == advance.withdraw_chassis) {
        economy.strip_mounts(g, *g.hangar[i]);
        g.hangar[i].reset();
        bay = i;
        break;
      }
    }
    if(bay >= 0) {
      if(g.player.bay == bay) {
        g.player.bay = -1;
      }
      for(int s{0}; s < 3; ++s) {
        auto &p{g.roster.at(s * 12 + g.members[s])};
        if(p.bay == bay) {
          p.bay = -1;
        }
      }
    }
  }
  return report;
}
} // namespace earthsiege2

#include "career.h"
#include <algorithm>
#include <stdexcept>

namespace earthsiege2 {
namespace {
template<size_t N> auto shuffle_slots(random_state &random)->std::array<int16_t, N> {
  // Original Util_Shuffle fills a randomly chosen empty slot with each next
  // value. A swapping Fisher-Yates consumes the same draws but gives a different roster.
  std::array<int16_t, N> slots;
  slots.fill(-1);
  for(size_t value{0}; value < N; ++value) {
    int rank{random.bounded(N - value)};
    for(auto &slot : slots) {
      if(slot == -1 && !rank--) {
        slot = value;
        break;
      }
    }
  }
  return slots;
}
} // anonymous namespace

auto start_career(campaign_catalog const &catalog, std::string name, int16_t skill, random_state &random)->saved_game {
  if(name.size() >= 30 || skill < 0 || skill > 3) throw std::invalid_argument{"invalid pilot registration"};
  saved_game g;
  g.state = 2;
  g.free_build_slots = 5;
  for(int i{0}; i < 5; ++i) g.build_queue[i] = {static_cast<int16_t>(i), 0};
  for(size_t i{0}; i < g.inventory.size(); ++i) g.inventory[i].unlocked = catalog.weapons[i].unlocked;
  for(auto const &u : catalog.initial_stock) g.inventory.at(u.weapon).units.insert(g.inventory.at(u.weapon).units.begin(), u);
  for(size_t squad{0}; squad < 3; ++squad) {
    auto const columns{shuffle_slots<4>(random)};
    auto const rows{shuffle_slots<3>(random)};
    for(size_t row{0}; row < 3; ++row) {
      for(size_t col{0}; col < 4; ++col) {
        auto &p{g.roster[squad * 12 + row * 4 + col]};
        p.roster = columns[col] + squad * 4;
        p.name_index = rows[row] + p.roster * 3;
        p.name = catalog.names.at(p.name_index);
        int const draw{random.bounded(100)};
        p.skill = draw < 70 ? 0 : draw < 85 ? 1 : draw < 95 ? 2 : 3;
        p.rank = std::min<int16_t>(p.skill, 2);
      }
    }
  }
  g.player.name_index = random.bounded(11);
  g.player.name = std::move(name);
  g.player.skill = skill;
  g.player.bay = 0;
  g.player.position = 0;
  g.player.active = 1;
  g.strength = 1;
  g.members = {0, 0, 0, 1, 1, 1};
  g.hangar = catalog.initial_hangar;
  for(size_t i{0}; i < g.availability.size(); ++i) g.availability[i] = catalog.chassis[i][7];
  g.career.stage = 1;
  g.salvage = 100000 + random.bounded(11) * 1000;
  return g;
}

auto load_career_mission(resource_store const &resources, campaign_catalog const &catalog, saved_game &g, random_state &random)->mission_compilation {
  if(g.career.stage <= 0) throw std::invalid_argument{"campaign mission requires a campaign stage"};
  auto const &stage{catalog.stages.at(g.career.stage)};
  auto const &path{stage.missions.at(g.career.mission)};
  mission_compile_state state;
  state.flags = g.flags;
  state.random = random;
  state.flags[1] = g.career.stage;
  state.flags[2] = g.career.mission;
  state.flags[3] = 0;
  for(int i{4}; i < 7; ++i) state.flags[i] = state.random.bounded(12);
  auto result{compile_mission(read_mission_source(resources.read(path, program::shell)), resources.read(path.substr(0, path.size() - 4) + ".eng", program::shell), state)};
  auto &header{result.script.header};
  header[0] = stage.world;
  header[5] = header[6] = 0;
  header[7] = g.player.skill;
  if(result.text_package) {
    auto const &p{*result.text_package};
    if(p.size() != 72) throw std::runtime_error{"invalid briefing package"};
    auto &c{g.career};
    std::copy_n(p.begin() + 1, 10, c.objectives.begin());
    std::copy_n(p.begin() + 11, 30, c.briefing.begin());
    std::copy_n(p.begin() + 41, 30, c.intelligence.begin());
    c.movie = p.back();
    c.objective_count = std::ranges::count_if(c.objectives, [](auto v){return v != -1;});
    c.briefing_count = std::ranges::count_if(c.briefing, [](auto v){return v != -1;});
    c.intelligence_count = std::ranges::count_if(c.intelligence, [](auto v){return v != -1;});
  }
  auto const &group{result.script.table(mission_block::groups).at(0)};
  g.positions = 1;
  while(g.positions < 20 && group.at(25 + g.positions) != -1) ++g.positions;
  if(g.positions > 4) throw std::runtime_error{"too many player squad positions"};
  g.strength = g.player.active;
  for(int i{0}; i < 3; ++i) {
    auto &p{g.roster.at(i * 12 + g.members[i])};
    if(p.position != -1) p.active = p.position < g.positions && p.bay != -1;
    g.strength += p.active;
  }
  g.flags = state.flags;
  random = state.random;
  return result;
}

auto advance_career(saved_game &g, campaign_catalog const &catalog, bool won)->campaign_advance {
  auto &c{g.career};
  if(++c.mission >= static_cast<int>(catalog.stages.at(c.stage).missions.size())) {
    ++c.stage;
    c.mission = 0;
  }
  campaign_advance r;
  if(won && c.stage == static_cast<int>(catalog.stages.size())) {
    r.state = 1;
  } else if(!won && (!c.mission || c.stage > 4)) {
    r.state = 0;
  } else {
    r.state = 2;
  }
  if(r.state == 2 && c.stage == 1) {
    if(c.mission == 3) r.transfer_bay = 4;
    if(c.mission == 6) r.withdraw_chassis = 8;
  }
  g.state = r.state;
  return r;
}
void promote_pilot(pilot_record &p, bool is_player) {
  if(!p.active) return;
  if(p.skill < 3 && !is_player && (p.career_herc_kills + p.career_flyer_kills) % (p.position == 0 ? 20 : 10) == 0) ++p.skill;
  if(p.rank < 3 && p.missions % (p.position == 0 ? 10 : 15) == 0) ++p.rank;
}
void unlock_chassis(saved_game &g) {
  for(auto const [type, flag, value] : std::array<std::array<int, 3>, 4>{{{1, 60, 2}, {6, 62, 2}, {7, 61, 2}, {8, 63, 1}}}) {
    if(!g.availability[type]) {
      if(g.flags[flag] == value) g.availability[type] = 1;
      g.flags[flag] = 0;
    }
  }
}
auto grant_weapons(saved_game &g)->int {
  for(auto const [id, flag, value] : std::array<std::array<int, 3>, 8>{{{4, 52, 2}, {5, 53, 1}, {11, 50, 1}, {12, 51, 1}, {29, 57, 1}, {30, 56, 1}, {31, 58, 2}, {32, 59, 1}}}) {
    if(!g.inventory[id].unlocked) {
      if(g.flags[flag] == value) g.inventory[id].unlocked = 1;
      g.flags[flag] = 0;
    }
  }
  // Flags 43..49 overrun the original 22-entry table. No shipped mission writes
  // them; do not turn adjacent executable data into invalid armory indices.
  std::array<int, 22> constexpr weapons{18, 3, 4, 5, 10, 11, 12, 15, 27, 26, 17, 7, 6, 24, 23, 22, 25, 28, 29, 30, 31, 32};
  int granted{0};
  for(size_t i{0}; i < weapons.size(); ++i) {
    for(int j{0}; j < g.flags[21 + i]; ++j) {
      auto &stock{g.inventory[weapons[i]].units};
      stock.insert(stock.begin(), new_weapon_unit(weapons[i]));
      ++granted;
    }
  }
  return granted;
}
} // namespace earthsiege2

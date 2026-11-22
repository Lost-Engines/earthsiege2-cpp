#include "save_game.h"
#include <algorithm>
#include <stdexcept>
#include "resources/binary_writer.h"

namespace earthsiege2 {
namespace {
template<class T, size_t N> void read_array(binary_reader &file, std::array<T, N> &out) {
  for(auto &v : out) v = file.integer<T>();
}
template<class T, size_t N> void write_array(binary_writer &file, std::array<T, N> const &out) {
  for(auto v : out) file.integer(v);
}
auto read_unit(binary_reader &f)->weapon_unit {
  return {f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>()};
}
void write_unit(binary_writer &f, weapon_unit const &u) {
  f.integer(u.weapon);
  f.integer(u.category);
  f.integer(u.fitted_condition);
  f.integer(u.condition);
  f.integer(u.ammunition);
}
auto read_pilot(binary_reader &f)->pilot_record {
  pilot_record p;
  p.roster = f.integer<int16_t>();
  p.name_index = f.integer<int16_t>();
  auto const length{f.integer<uint16_t>()};
  if(!length || length > 30) f.fail("invalid pilot name length");
  auto name{f.take(length)};
  if(name.back()) f.fail("unterminated pilot name");
  p.name.assign(reinterpret_cast<char const *>(name.data()), name.size() - 1);
  p.bay = f.integer<int16_t>();
  p.active = f.integer<uint8_t>();
  for(auto v : {&p.skill, &p.position, &p.rank, &p.condition, &p.herc_kills, &p.flyer_kills,
                &p.base_kills, &p.career_herc_kills, &p.career_flyer_kills, &p.career_base_kills, &p.missions}) *v = f.integer<int16_t>();
  return p;
}
void write_pilot(binary_writer &f, pilot_record const &p) {
  if(p.name.size() >= 30) throw std::invalid_argument{"pilot name exceeds original field"};
  f.integer(p.roster);
  f.integer(p.name_index);
  f.integer<uint16_t>(p.name.size() + 1);
  f.string(p.name);
  f.integer(p.bay);
  f.integer(p.active);
  for(auto v : {p.skill, p.position, p.rank, p.condition, p.herc_kills, p.flyer_kills,
                p.base_kills, p.career_herc_kills, p.career_flyer_kills, p.career_base_kills, p.missions}) f.integer(v);
}
} // anonymous namespace

auto read_save(bytes data)->saved_game {
  binary_reader f{data, "saved career"};
  saved_game g;
  for(auto &stock : g.inventory) {
    stock.unlocked = f.integer<uint8_t>();
    auto count{f.integer<int16_t>()};
    if(count < 0 || static_cast<size_t>(count) > f.remaining() / 10) f.fail("invalid weapon stock count");
    for(int i{0}; i < count; ++i) stock.units.push_back(read_unit(f));
  }
  g.free_build_slots = f.integer<int16_t>();
  for(auto &q : g.build_queue) read_array(f, q);
  auto &c{g.career};
  c.stage = f.integer<int16_t>();
  c.mission = f.integer<int16_t>();
  c.objective_count = f.integer<int16_t>();
  read_array(f, c.objectives);
  c.briefing_count = f.integer<int16_t>();
  read_array(f, c.briefing);
  c.intelligence_count = f.integer<int16_t>();
  read_array(f, c.intelligence);
  c.movie = f.integer<int16_t>();
  for(auto &p : g.roster) p = read_pilot(f);
  read_array(f, g.members);
  g.positions = f.integer<int16_t>();
  g.strength = f.integer<int16_t>();
  g.player = read_pilot(f);
  auto count{f.integer<uint16_t>()};
  if(count > g.hangar.size()) f.fail("invalid hangar count");
  for(unsigned i{0}; i < count; ++i) {
    auto slot{f.integer<uint16_t>()};
    if(slot >= g.hangar.size() || g.hangar[slot]) f.fail("invalid or duplicate hangar bay");
    auto &h{g.hangar[slot].emplace()};
    h.type = f.integer<int16_t>();
    h.index = f.integer<int16_t>();
    read_array(f, h.condition);
    h.progress = f.integer<int16_t>();
    h.build_missions = f.integer<int16_t>();
    auto capacity{f.integer<uint16_t>()};
    auto occupied{f.integer<uint16_t>()};
    if(capacity > 10 || occupied > capacity) f.fail("invalid hardpoint count");
    h.mounts.resize(capacity);
    for(unsigned j{0}; j < occupied; ++j) {
      auto m{f.integer<uint16_t>()};
      if(m >= capacity || h.mounts[m]) f.fail("invalid or duplicate hardpoint");
      h.mounts[m] = read_unit(f);
    }
  }
  read_array(f, g.availability);
  g.salvage = f.integer<int32_t>();
  read_array(f, g.flags);
  g.state = f.integer<int16_t>();
  read_array(f, g.retained);
  auto tail{f.take(f.remaining())};
  g.trailing_data.assign(tail.begin(), tail.end());
  return g;
}

auto write_save(saved_game const &g)->std::vector<uint8_t> {
  binary_writer f;
  for(auto const &s : g.inventory) {
    if(s.units.size() > 32767) throw std::invalid_argument{"weapon stock exceeds original count"};
    f.integer(s.unlocked);
    f.integer<int16_t>(s.units.size());
    for(auto const &u : s.units) write_unit(f, u);
  }
  f.integer(g.free_build_slots);
  for(auto const &q : g.build_queue) write_array(f, q);
  auto const &c{g.career};
  f.integer(c.stage);
  f.integer(c.mission);
  f.integer(c.objective_count);
  write_array(f, c.objectives);
  f.integer(c.briefing_count);
  write_array(f, c.briefing);
  f.integer(c.intelligence_count);
  write_array(f, c.intelligence);
  f.integer(c.movie);
  for(auto const &p : g.roster) write_pilot(f, p);
  write_array(f, g.members);
  f.integer(g.positions);
  f.integer(g.strength);
  write_pilot(f, g.player);
  f.integer<uint16_t>(std::ranges::count_if(g.hangar, [](auto const &h){return h.has_value();}));
  for(size_t i{0}; i < g.hangar.size(); ++i) {
    if(g.hangar[i]) {
      auto const &h{*g.hangar[i]};
      if(h.mounts.size() > 10) throw std::invalid_argument{"invalid hardpoint capacity"};
      f.integer<int16_t>(i);
      f.integer(h.type);
      f.integer(h.index);
      write_array(f, h.condition);
      f.integer(h.progress);
      f.integer(h.build_missions);
      f.integer<int16_t>(h.mounts.size());
      f.integer<int16_t>(std::ranges::count_if(h.mounts, [](auto const &m){return m.has_value();}));
      for(size_t j{0}; j < h.mounts.size(); ++j) {
        if(h.mounts[j]) {
          f.integer<int16_t>(j);
          write_unit(f, *h.mounts[j]);
        }
      }
    }
  }
  write_array(f, g.availability);
  f.integer(g.salvage);
  write_array(f, g.flags);
  f.integer(g.state);
  write_array(f, g.retained);
  f.append(g.trailing_data);
  return f.take();
}

void restore_stock_order(saved_game &g) {
  for(auto &s : g.inventory) std::ranges::reverse(s.units);
}

auto export_squad(saved_game const &g)->squad_data {
  squad_data squad;
  auto add{[&](pilot_record const &p){
    if(p.bay < 0 || static_cast<size_t>(p.bay) >= g.hangar.size() || !g.hangar[p.bay]) throw std::runtime_error{"pilot has no assigned HERC"};
    auto const &h{*g.hangar[p.bay]};
    squad_member m;
    m.pilot = p.name_index;
    m.skill = p.skill;
    m.chassis = h.type;
    for(auto const &u : h.mounts) {
      m.weapons.push_back(u ? u->weapon : 0);
      m.ammunition.push_back(u ? u->ammunition : 5);
    }
    m.condition = h.condition;
    squad.members.push_back(std::move(m));
  }};
  add(g.player);
  if(g.positions < 1 || g.positions > 4) throw std::runtime_error{"invalid squad position count"};
  for(int i{0}; i < g.positions - 1; ++i) {
    if(g.members[i] < 0 || g.members[i] >= 12) throw std::runtime_error{"invalid selected squadmate"};
    auto const &p{g.roster[i * 12 + g.members[i]]};
    if(p.active) add(p);
  }
  for(auto const &s : g.inventory) squad.unlocked.push_back(s.unlocked);
  return squad;
}

auto read_results(bytes data, size_t count)->mission_results {
  binary_reader f{data, "mission results"};
  mission_results r;
  r.outcome = f.integer<int16_t>();
  r.salvage = f.integer<int32_t>();
  auto const recovered{f.integer<uint16_t>()};
  if(recovered > f.remaining() / 4) f.fail("invalid recovered weapon count");
  r.recovered_weapons.resize(recovered);
  for(auto &w : r.recovered_weapons) read_array(f, w);
  if(count > f.remaining() / 72) f.fail("missing machine results");
  r.machines.resize(count);
  for(auto &m : r.machines) {
    read_array(f, m.condition);
    m.herc_kills = f.integer<int16_t>();
    m.base_kills = f.integer<int16_t>();
    m.flyer_kills = f.integer<int16_t>();
  }
  auto tail{f.take(f.remaining())};
  r.trailing_data.assign(tail.begin(), tail.end());
  return r;
}
auto write_results(mission_results const &r)->std::vector<uint8_t> {
  if(r.recovered_weapons.size() > 32767) throw std::invalid_argument{"too many recovered weapons"};
  binary_writer f;
  f.integer(r.outcome);
  f.integer(r.salvage);
  f.integer<uint16_t>(r.recovered_weapons.size());
  for(auto const &w : r.recovered_weapons) write_array(f, w);
  for(auto const &m : r.machines) {
    write_array(f, m.condition);
    f.integer(m.herc_kills);
    f.integer(m.base_kills);
    f.integer(m.flyer_kills);
  }
  f.append(r.trailing_data);
  return f.take();
}
} // namespace earthsiege2

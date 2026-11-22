#include "campaign_catalog.h"
#include <stdexcept>
#include "resources/strings.h"

namespace earthsiege2 {
namespace {
auto catalog_unit(binary_reader &f)->weapon_unit {
  auto u{new_weapon_unit(f.integer<int16_t>())};
  u.condition = f.integer<int16_t>();
  u.ammunition = f.integer<int16_t>();
  return u;
}
auto catalog_machine(binary_reader &f)->hangar_machine {
  static std::array<int16_t, 9> constexpr capacities{3, 5, 5, 8, 9, 9, 10, 4, 7};
  hangar_machine h;
  h.type = h.index = f.integer<int16_t>();
  if(h.type < 0 || h.type >= 9) f.fail("invalid chassis type");
  h.condition.fill(100);
  h.progress = f.integer<int16_t>();
  h.build_missions = f.integer<int16_t>();
  h.mounts.resize(capacities[h.type]);
  auto count{f.integer<uint16_t>()};
  if(count > h.mounts.size()) f.fail("invalid occupied hardpoint count");
  for(unsigned i{0}; i < count; ++i) {
    auto slot{f.integer<uint16_t>()};
    if(slot >= h.mounts.size() || h.mounts[slot]) f.fail("invalid hardpoint slot");
    h.mounts[slot] = catalog_unit(f);
  }
  return h;
}
} // anonymous namespace
auto weapon_category(int16_t id)->int16_t {
  return id >= 0 && id < 19 ? id : id >= 22 && id < 33 ? id - 3 : -1;
}
auto new_weapon_unit(int16_t id, int16_t condition)->weapon_unit {
  return {id, weapon_category(id), condition, 100, 5};
}

campaign_catalog::campaign_catalog(resource_store const &resources) {
  binary_reader w{resources.read("gam/weapons.dat", program::shell), "weapon catalog"};
  if(w.integer<uint16_t>() != weapons.size()) w.fail("unexpected weapon count");
  std::array<bool, 33> seen{};
  for(size_t i{0}; i < weapons.size(); ++i) {
    auto id{w.integer<uint16_t>()};
    if(id >= weapons.size() || seen[id]) w.fail("invalid weapon catalog id");
    seen[id] = true;
    auto code{w.take(w.integer<uint16_t>())};
    if(code.empty() || code.back()) w.fail("invalid weapon code");
    auto &entry{weapons[id]};
    entry.code.assign(reinterpret_cast<char const *>(code.data()), code.size() - 1);
    entry.price_tons = w.integer<int16_t>();
    entry.unlocked = w.integer<uint8_t>();
    entry.rank = w.integer<int16_t>();
  }
  auto count{w.integer<uint16_t>()};
  for(unsigned i{0}; i < count; ++i) initial_stock.push_back(catalog_unit(w));
  w.require_end();
  binary_reader c{resources.read("gam/herc_inf.dat", program::shell), "chassis catalog"};
  if(c.integer<uint16_t>() != chassis.size()) c.fail("unexpected chassis count");
  for(auto &entry : chassis) {
    for(auto &v : entry) v = c.integer<int16_t>();
  }
  c.require_end();
  binary_reader h{resources.read("gam/hercs.dat", program::shell), "starting hangar"};
  count = h.integer<uint16_t>();
  if(count > initial_hangar.size()) h.fail("invalid starting hangar count");
  for(unsigned i{0}; i < count; ++i) {
    auto slot{h.integer<uint16_t>()};
    if(slot >= initial_hangar.size() || initial_hangar[slot]) h.fail("invalid starting bay");
    initial_hangar[slot] = catalog_machine(h);
  }
  h.require_end();
  std::array<std::string_view, 9> constexpr stems{"outl", "rapt", "toma", "sams", "colo", "apoc", "ogre", "mavr", "razr"};
  for(size_t i{0}; i < stems.size(); ++i) {
    binary_reader f{resources.read("gam/ini_" + std::string{stems[i]} + ".dat", program::shell), "practice loadout"};
    practice_fits[i] = catalog_machine(f);
    f.require_end();
  }
  names = read_indexed_strings(resources.read("eng/esnames.bin", program::shell));
  auto paths{read_indexed_strings(resources.read("eng/missions.bin", program::shell))};
  binary_reader table{resources.read("gam/career.dat", program::shell), "career stages"};
  count = table.integer<uint16_t>();
  if(count > table.remaining() / 4) table.fail("invalid career stage count");
  stages.resize(count);
  for(auto &stage : stages) {
    stage.world = table.integer<int16_t>();
    auto missions{table.integer<uint16_t>()};
    for(unsigned i{0}; i < missions; ++i) {
      auto index{table.integer<uint16_t>()};
      if(index >= paths.size()) table.fail("invalid mission name");
      stage.missions.push_back(normalise_path(paths[index]));
    }
  }
  table.require_end();
}
} // namespace earthsiege2

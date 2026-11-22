#include "herc.h"
#include <algorithm>
#include <set>

namespace earthsiege2 {

auto read_hardpoints(bytes source)->std::vector<hardpoint> {
  binary_reader file{source, "hardpoints"};
  std::vector<hardpoint> result(file.integer<uint16_t>());
  for(auto &h : result) {
    h.part = file.integer<int16_t>();
    h.pitch_node = file.integer<int16_t>();
    h.yaw_node = file.integer<int16_t>();
    h.mounting = file.integer<uint8_t>();
    h.chain = file.integer<uint8_t>();
    for(auto &v : h.retained) v = file.integer<int16_t>();
    for(auto &v : h.offset) v = file.integer<int16_t>();
    h.link = file.integer<int8_t>();
    h.slot = file.integer<uint8_t>();
    h.tail = file.integer<int16_t>();
  }
  file.require_end();
  return result;
}

auto read_weapon_templates(bytes source)->std::vector<weapon_template> {
  binary_reader file{source, "weapon templates"};
  std::vector<weapon_template> result(file.integer<uint16_t>());
  for(auto &t : result) {
    auto &d{t.damage};
    d.armour = file.integer<int16_t>();
    d.debris = file.integer<int8_t>();
    d.sequence = file.integer<int8_t>();
    d.parent = file.integer<int8_t>();
    d.flags = file.integer<uint8_t>();
    d.dependents.resize(file.integer<uint16_t>());
    for(auto &pair : d.dependents) {
      for(auto &v : pair) v = file.integer<int16_t>();
    }
    t.collision.component = file.integer<int16_t>();
    t.collision.spheres.resize(file.integer<uint16_t>());
    for(auto &sphere : t.collision.spheres) {
      for(auto &v : sphere) v = file.integer<int16_t>();
    }
    for(auto &v : t.models) v = file.integer<int16_t>();
    t.internal_max = file.integer<int16_t>();
    t.minimum_range = file.integer<int32_t>();
    t.range = file.integer<int32_t>();
    t.ai_shot_cost = file.integer<int16_t>();
    t.energy_low = file.integer<int16_t>();
    t.shot_cost = file.integer<int16_t>();
    t.magazine = file.integer<int16_t>();
    t.barrels = file.integer<int16_t>();
    t.projectile = file.integer<int16_t>();
    for(auto &v : t.muzzle) v = file.integer<int16_t>();
    for(auto &v : t.side) v = file.integer<int16_t>();
    t.refire = file.integer<int16_t>();
    t.combat_value = file.integer<int16_t>();
    t.damage_icon = file.integer<int16_t>();
  }
  file.require_end();
  return result;
}

auto read_loadout(bytes source)->loadout {
  binary_reader file{source, "loadout"};
  loadout result;
  result.chassis = file.integer<int16_t>();
  result.condition = file.integer<int16_t>();
  result.build_missions = file.integer<int16_t>();
  result.slots.resize(file.integer<uint16_t>());
  std::set<int16_t> seen;
  for(auto &s : result.slots) {
    s.slot = file.integer<int16_t>();
    s.weapon = file.integer<int16_t>();
    s.condition = file.integer<int16_t>();
    s.ammo = file.integer<int16_t>();
    if(!seen.insert(s.slot).second) file.fail("duplicate loadout slot");
  }
  file.require_end();
  return result;
}

auto chassis_profile::field(size_t offset) const->int16_t {
  binary_reader file{raw, "chassis profile"};
  file.seek(offset);
  return file.integer<int16_t>();
}

auto read_chassis_profile(bytes source)->chassis_profile {
  binary_reader file{source, "chassis profile"};
  chassis_profile result;
  std::ranges::copy(file.take(result.raw.size()), result.raw.begin());
  file.require_end();
  binary_reader name{bytes{result.raw}.subspan(86, 12)};
  result.name = name.cstring();
  for(size_t i{46}; i < 96; ++i) {
    auto const value{std::bit_cast<int8_t>(result.raw[i])};
    if(value < 0) break;
    result.lod_parts.push_back(value);
  }
  result.texture_group = result.field(148);
  return result;
}

} // namespace earthsiege2

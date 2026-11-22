#include "structures.h"

namespace earthsiege2 {

auto read_structure_types(bytes data)->std::vector<structure_type> {
  binary_reader file{data, "structure types"};
  std::vector<structure_type> result(file.integer<uint16_t>());
  for(auto &s : result) {
    s.retained = file.integer<int16_t>();
    s.shape = file.integer<int16_t>();
    s.hulk = file.integer<int16_t>();
    s.threads = file.integer<int16_t>();
    s.fire_shape = file.integer<int16_t>();
    for(auto &v : s.fire_point) v = file.integer<int16_t>();
    s.death_effect = file.integer<int16_t>();
    auto const count{file.integer<uint16_t>()};
    if(count > file.remaining() / 30) file.fail("structure components exceed file");
    s.components.resize(count);
    for(auto &c : s.components) {
      c.maximum_damage = file.integer<int16_t>();
      c.cell_sequence = file.integer<int16_t>();
      c.death_effect = file.integer<int16_t>();
      c.fire_shape = file.integer<int16_t>();
      c.debris = file.integer<int16_t>();
      for(auto &v : c.fire_point) v = file.integer<int16_t>();
      for(auto &v : c.position) v = file.integer<int16_t>();
      for(auto &v : c.smoke_spread) v = file.integer<int16_t>();
      c.parent = file.integer<int16_t>();
    }
    for(auto &v : s.tail_retained) v = file.integer<int16_t>();
    s.invulnerable = file.integer<int16_t>();
    for(auto &v : s.thread_rates) v = file.integer<int16_t>();
    s.cell_sequence = file.integer<int16_t>();
    s.cell_interval = file.integer<int16_t>();
    s.silhouette = file.integer<int16_t>();
    s.hit_radius = file.integer<int16_t>();
    s.aim_height = file.integer<int16_t>();
    s.armament = file.integer<int16_t>();
    s.collision = file.integer<int16_t>();
    s.vehicle = file.integer<int16_t>();
  }
  file.require_end();
  return result;
}

auto read_mobile_formations(bytes data, bool flyers)->std::vector<std::vector<vec3<int32_t>>> {
  binary_reader file{data, "mobile formations"};
  std::vector<std::vector<vec3<int32_t>>> result(file.integer<uint16_t>());
  for(auto &formation : result) {
    formation.resize(flyers ? 3 : 7);
    for(auto &member : formation) {
      member[0] = file.integer<int16_t>();
      member[1] = file.integer<int16_t>();
      member[2] = flyers ? file.integer<int16_t>() : 0;
    }
  }
  file.require_end();
  return result;
}

} // namespace earthsiege2

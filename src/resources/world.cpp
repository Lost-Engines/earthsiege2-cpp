#include "world.h"

namespace earthsiege2 {

auto read_world_settings(bytes source)->world_settings {
  binary_reader file{source, "world settings"};
  world_settings result;
  for(auto &v : result.sky) v = file.integer<int16_t>();
  for(auto &v : result.fields) v = file.integer<int16_t>();
  for(auto &band : result.distance_bands) {
    auto const count{file.integer<uint32_t>()};
    if(count > file.remaining() / 4) file.fail("world distance band exceeds file");
    band.resize(count);
    for(auto &v : band) v = file.integer<int32_t>();
  }
  result.ramp_rows = file.integer<int16_t>();
  result.ramp_columns = file.integer<int16_t>();
  if(result.ramp_rows < 2 || result.ramp_columns < 1 || result.ramp_columns > 256) file.fail("invalid world palette ranges");
  result.first_ranges.resize(result.ramp_columns);
  result.last_ranges.resize(result.ramp_columns);
  for(auto &pair : result.first_ranges) {
    for(auto &v : pair) v = file.integer<int16_t>();
  }
  result.retained = file.integer<int16_t>();
  for(auto &pair : result.last_ranges) {
    for(auto &v : pair) v = file.integer<int16_t>();
  }
  for(auto &pair : result.blend) {
    for(auto &v : pair) v = file.integer<int16_t>();
  }
  for(auto &v : result.tail_words) v = file.integer<int16_t>();
  for(auto &v : result.tail_longs) v = file.integer<int32_t>();
  for(auto &v : result.names) v = file.cstring();
  file.require_end();
  return result;
}

auto read_material_table(bytes source)->material_table {
  binary_reader file{source, "terrain materials"};
  material_table result;
  auto const count{file.integer<uint32_t>()};
  if(count > file.remaining() / 8) file.fail("terrain material count exceeds file");
  result.materials.resize(count);
  for(auto &m : result.materials) {
    m.frame = file.integer<int32_t>();
    m.block_shift = file.integer<int32_t>();
  }
  auto const extra{file.integer<uint32_t>()};
  if(extra > file.remaining() / 12) file.fail("terrain material trailer exceeds file");
  result.trailer.resize(extra);
  for(auto &t : result.trailer) {
    for(auto &v : t) v = file.integer<int32_t>();
  }
  file.require_end();
  return result;
}

auto read_base_formations(bytes source)->std::vector<base_formation> {
  binary_reader file{source, "base formations"};
  auto const count{file.integer<uint32_t>()};
  if(count > file.remaining() / 20) file.fail("base formation count exceeds file");
  std::vector<base_formation> result(count);
  for(auto &f : result) {
    auto const members{file.integer<uint32_t>()};
    if(members > file.remaining() / 10) file.fail("base formation member count exceeds file");
    f.members.resize(members);
    for(auto &m : f.members) {
      m.x = file.integer<int32_t>();
      m.y = file.integer<int32_t>();
      m.heading = file.integer<int16_t>();
    }
    f.material = file.integer<int32_t>();
    for(auto &v : f.anchor) v = file.integer<int32_t>();
    f.dimension = file.integer<uint32_t>();
    if(f.dimension > 255 || f.dimension * (f.dimension + 1) > file.remaining()) file.fail("base formation mask exceeds file");
    for(size_t row{0}; row < f.dimension; ++row) {
      if(file.integer<uint8_t>() != f.dimension) file.fail("base formation mask row differs from its dimension");
      auto const data{file.take(f.dimension)};
      f.mask.insert(f.mask.end(), data.begin(), data.end());
    }
  }
  file.require_end();
  return result;
}

} // namespace earthsiege2

#include "damage.h"
namespace earthsiege2 {
auto read_damage_table(bytes source)->damage_table {
  binary_reader f{source, "damage table"};
  damage_table t;
  t.internals.resize(f.integer<uint16_t>());
  for(auto &x : t.internals) {
    x = f.integer<int16_t>();
  }
  t.pieces.resize(f.integer<uint16_t>());
  for(auto &p : t.pieces) {
    p.armour = f.integer<int16_t>();
    p.debris = f.integer<int8_t>();
    p.sequence = f.integer<int8_t>();
    p.parent = f.integer<int8_t>();
    p.flags = f.integer<uint8_t>();
    p.dependents.resize(f.integer<uint16_t>());
    for(auto &d : p.dependents) {
      d = {f.integer<int16_t>(), f.integer<int16_t>()};
      if(d[0] < 0 || d[1] < 0 || size_t(d[1]) >= t.internals.size()) {
        f.fail("invalid dependent");
      }
    }
    if(p.parent < -1 || (p.parent >= 0 && size_t(p.parent) >= t.pieces.size())) {
      f.fail("invalid parent");
    }
  }
  f.require_end();
  return t;
}
} // namespace earthsiege2

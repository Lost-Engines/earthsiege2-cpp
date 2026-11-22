#include "effects.h"
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto read_explosion_catalog(bytes source)->explosion_catalog {
  binary_reader f{source, "explosion table"};
  explosion_catalog result;
  result.shapes.resize(f.integer<uint16_t>());
  for(auto &s : result.shapes) {
    s.sequence = f.integer<int16_t>();
    s.bank = f.integer<int16_t>();
  }
  result.types.resize(f.integer<uint16_t>());
  for(auto &t : result.types) {
    for(auto p : {&t.shape, &t.interval, &t.ground_shape, &t.light_mode}) {
      *p = f.integer<int16_t>();
    }
    for(auto &v : t.intensity) {
      v = f.integer<int16_t>();
    }
    t.radius = f.integer<int32_t>();
    t.sound = f.integer<int16_t>();
    t.render_class_flag = f.integer<int16_t>();
    if(t.shape < 0 || size_t(t.shape) >= result.shapes.size()) {
      f.fail("invalid explosion shape");
    }
  }
  f.require_end();
  return result;
}
auto explosion_catalog::ramp_word(size_t type, size_t frame) const->int16_t {
  size_t word = type * 20 + 4 + frame;
  if(word / 20 >= types.size()) {
    return 0;
  }
  auto const &t = types[word / 20];
  size_t field = word % 20;
  if(field >= 4 && field < 16) {
    return t.intensity[field - 4];
  }
  switch(field) {
  case 0:
    return t.shape;
  case 1:
    return t.interval;
  case 2:
    return t.ground_shape;
  case 3:
    return t.light_mode;
  case 16:
    return wrap_word(t.radius);
  case 17:
    return wrap_word(t.radius >> 16);
  case 18:
    return t.sound;
  default:
    return t.render_class_flag;
  }
}
auto read_debris_groups(bytes source)->std::vector<debris_group> {
  binary_reader f{source, "debris table"};
  std::vector<debris_group> result(f.integer<uint16_t>());
  for(auto &g : result) {
    g.throw_count = f.integer<int16_t>();
    g.pieces.resize(f.integer<uint16_t>());
    for(auto &p : g.pieces) {
      for(auto v : {&p.shape, &p.weight, &p.child_group, &p.death_effect}) {
        *v = f.integer<int16_t>();
      }
      auto angle = [&]{
        int v = f.integer<int16_t>();
        return v == -1 ? -1 : wrap_word(v * 182);
      };
      p.orientation = angle();
      p.bearing = angle();
      p.mass = f.integer<int16_t>();
    }
  }
  f.require_end();
  return result;
}
auto read_fire_banks(bytes source)->std::vector<uint8_t> {
  binary_reader f{source, "fire bank table"};
  auto banks = f.take(f.integer<uint32_t>());
  f.require_end();
  return {banks.begin(), banks.end()};
}
} // namespace earthsiege2

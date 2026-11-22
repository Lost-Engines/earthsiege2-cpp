#include "beams.h"
#include <algorithm>
#include "fixed_math.h"
namespace earthsiege2 {
namespace {
auto tracer(int16_t subtype, vec3<int32_t> const &start, vec3<int32_t> const &end, beam_type const &type,
            int owner, random_state &random)->beam_tracer {
  beam_tracer r;
  r.subtype = subtype;
  r.position = start;
  r.owner = owner;
  r.jagged = subtype == 1 || subtype == 7;
  vec3<int32_t> delta;
  for(size_t i = 0; i < 3; ++i) {
    delta[i] = wrap_long(int64_t(end[i]) - start[i]);
  }
  auto magnitude = fast_distance(delta);
  r.quads = r.jagged ? (magnitude >> 10) + 1 : 1;
  if(!r.jagged) {
    r.points = {start, end};
    return r;
  }
  auto scale = magnitude ? wrap_word((int64_t(1024) << 16) / magnitude) : int16_t(0);
  for(auto &v : delta) {
    v = fixed_multiply(v, scale, 16);
  }
  auto at = start;
  for(int i = 0; i <= r.quads; ++i) {
    auto p = i == r.quads ? end : at;
    if(i) {
      for(auto &v : p) {
        v = wrap_long(int64_t(v) + (random.next() & 127));
    }
      }
    r.points.push_back({p[0], p[1], wrap_long(int64_t(p[2]) + type.half_width)});
    r.points.push_back(p);
    for(size_t j = 0; j < 3; ++j) {
      at[j] = wrap_long(int64_t(at[j]) + delta[j]);
    }
  }
  return r;
}
} // anonymous namespace
auto fire_beam(int16_t subtype, model_transform &frame, int32_t range, int16_t power, int owner,
               beam_type const &type, projectile_type const &p, random_state &random, beam_world &world)
->std::vector<beam_tracer> {
  projectile_ray ray;
  ray.frame = frame;
  ray.length = range;
  ray.slack = 200;
  ray.armour = wrap_word((p.armour_damage * power) >> 10);
  ray.shield = wrap_word((p.shield_damage * power) >> 10);
  ray.splash = p.splash;
  ray.owner = owner;
  ray.shot_type = 5;
  std::copy(p.shield_effects.begin(), p.shield_effects.end(), ray.effects.begin());
  std::copy(p.ground_effects.begin(), p.ground_effects.end(), ray.effects.begin() + 4);
  std::copy(p.armour_effects.begin(), p.armour_effects.end(), ray.effects.begin() + 8);
  auto hit = world.hit(ray);
  world.sound(11, frame.translation);
  auto length = hit ? hit : range;
  auto end = transform_point({0, length, 0}, frame);
  std::vector<beam_tracer> result;
  if(subtype != 1 && subtype != 7) {
    auto step = rotate_vector({0, 5000, 0}, frame);
    while(length > 5000) {
      auto next = frame.translation;
      for(size_t i = 0; i < 3; ++i) {
        next[i] = wrap_long(int64_t(next[i]) + step[i]);
      }
      result.push_back(tracer(subtype, frame.translation, next, type, owner, random));
      frame.translation = next;
      length -= 5000;
    }
  }
  result.push_back(tracer(subtype, frame.translation, end, type, owner, random));
  return result;
}
auto tick_beam(beam_tracer &tracer, int16_t delta)->bool {
  tracer.timer = countdown(tracer.timer, delta);
  return !tracer.timer;
}
} // namespace earthsiege2

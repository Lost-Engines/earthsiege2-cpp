#include "aircraft_motion.h"
#include <algorithm>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
void move_aircraft(flight_state &s, aircraft_status &status, int16_t delta, bool flyer,
                   vec3<int32_t> const &camera, std::optional<vec3<int32_t>> const &target,
                   aircraft_world &world) {
  auto frame = rotation_transform(s.angles);
  frame.translation = s.position;
  status.cached = true;
  auto kick{[&](size_t axis, int change){
    s.rates[axis] = wrap_word(int64_t(s.rates[axis]) + change);
    s.angles[axis] = wrap_word(int(s.angles[axis]) + s.rates[axis]);
    status.cached = false;
  }};
  auto distance{[&](vec3<int32_t> const &p){
    vec3<int32_t> v;
    for(size_t i{0}; i < 3; ++i) {
      v[i] = wrap_long(int64_t(s.position[i]) - p[i]);
    }
    return fast_distance(v);
  }};
  if(flyer) {
    for(size_t i{0}; i < 3; ++i) {
      s.position[i] = wrap_long(int64_t(s.position[i]) + s.world[i]);
    }
    frame.translation = s.position;
    struct probe {
      vec3<int32_t> offset;
      size_t axis;
      int gain;
    };
    for(auto const &q : std::array<probe, 4>{{{{1000, -420, -300}, 1, -4000},
                                              {{-1000, -420, -300}, 1, 4000},
                                              {{0, 1000, 0}, 0, 2000},
                                              {{0, 15000, -1500}, 0, 20}}}) {
      auto p = transform_point(q.offset, frame);
      auto z = world.height(p);
      if(z > p[2]) {
        if(!q.axis) {
          s.rates[0] = std::max<int16_t>(0, s.rates[0]);
        }
        kick(q.axis,
             (q.gain < 0 ? -1 : 1) * fixed_multiply(std::abs(q.gain), wrap_long(int64_t(z) - p[2]), 10));
      }
    }
    s.position[2] = std::max(s.position[2], wrap_long(int64_t(world.height(s.position)) + 500));
    if(s.body[1] > 0) {
      if(distance(camera) < 30000) {
        if(!status.heard) {
          world.sound_start(49);
        }
        status.heard = true;
      } else {
        status.heard = false;
      }
    }
    return;
  }
  std::array<int16_t, 5> constexpr components{8, 7, 4, 5, 0};
  std::array<vec3<int32_t>, 5> constexpr offsets{
      {{1000, -700, -100}, {-1000, -700, -100}, {-450, -500, 0}, {450, -500, 0}, {0, 1000, 0}}};
  std::array<vec3<int32_t>, 5> probes;
  for(size_t i{0}; i < 5; ++i) {
    probes[i] = transform_point(offsets[i], frame);
  }
  if(!status.immobile) {
    for(size_t i{0}; i < 3; ++i) {
      s.position[i] = wrap_long(int64_t(s.position[i]) + integrate(s.world[i], delta));
    }
  }
  for(size_t i{0}; i < 5; ++i) {
    auto comp = components[i];
    if(!status.health.at(comp)) {
      continue;
    }
    bool wing = i < 2;
    bool nose = comp == 0;
    auto p = wing || nose ? transform_point(offsets[i], frame) : probes[i];
    auto z = wing || nose ? world.height(p) : 0;
    frame.translation = probes[i];
    bool ground = (wing || nose) && z > p[2];
    if(!ground && !world.ray(frame, s.body[1], wing ? 300 : nose ? 200 : 150)) {
      continue;
    }
    int32_t armour;
    if(wing) {
      kick(1,
           (comp == 8 ? -1 : 1) * (ground ? fixed_multiply(4000, wrap_long(int64_t(z) - p[2]), 10) : 4000));
      armour = ground ? fixed_multiply(s.body[1], 500, 10) : 1000;
    } else if(!nose) {
      kick(1, comp == 4 ? 8000 : -8000);
      armour = 5000;
    } else {
      s.rates[0] = std::max<int16_t>(0, s.rates[0]);
      kick(0, ground ? fixed_multiply(2000, wrap_long(int64_t(z) - p[2]), 10) : 2000);
      armour = ground ? fixed_multiply(s.body[1], 1000, 10) : 5000;
    }
    if(ground) {
      p[2] = z;
    }
    // The right-side damage call uses the saved left-side probe in retail.
    world.damage(comp, comp == 5 ? probes[2] : p, wrap_word(armour), 8000);
    if(nose && !status.health[0]) {
      world.debris(3, p);
      status.immobile = true;
    }
  }
  if(status.health[4] && status.health[5] && status.health[0]) {
    auto p = transform_point({0, 15000, -1500}, frame);
    auto z = world.height(p);
    if(z > p[2]) {
      s.rates[0] = std::max<int16_t>(0, s.rates[0]);
      kick(0, fixed_multiply(20, wrap_long(int64_t(z) - p[2]), 10));
    }
  }
  auto z = world.height(s.position);
  if(z > s.position[2]) {
    s.position[2] = z;
    world.damage(6, s.position, wrap_word(fixed_multiply(s.body[1], 5000, 10)), 8000);
    if(!status.health[6]) {
      world.debris(3, s.position);
      status.immobile = true;
    }
  }
  if(status.player) {
    if(status.dead) {
      world.sound_stop(45);
    } else {
      auto pitch = std::clamp(wrap_long(int64_t(fast_distance(s.body)) * 16 + 28000), 0, 65535);
      world.sound_pitch(45, uint16_t(pitch));
      world.sound_position(45, s.position);
    }
  }
  world.converge(target ? distance(*target) : 0);
}
} // namespace earthsiege2

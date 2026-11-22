#include "structure_weapons.h"
#include <algorithm>
#include "simulation/fixed_math.h"
#include "simulation/projectile_motion.h"
namespace earthsiege2 {
namespace {
auto difference(vec3<int32_t> const &a, vec3<int32_t> const &b)->vec3<int32_t> {
  vec3<int32_t> r;
  for(size_t i{0}; i < 3; ++i) {
    r[i] = wrap_long(int64_t(a[i]) - b[i]);
  }
  return r;
}
auto aim_point(structure_target const &t)->vec3<int32_t> {
  vec3<int32_t> r;
  for(size_t i{0}; i < 3; ++i) {
    r[i] = wrap_long(int64_t(t.position[i]) + t.aim[i]);
  }
  return r;
}
} // anonymous namespace
auto read_transport_weapons(bytes data)->std::vector<transport_weapon> {
  binary_reader file{data, "transport weapons"};
  std::vector<transport_weapon> result(file.integer<uint16_t>());
  for(auto &w : result) {
    w.pitch = file.integer<int16_t>();
    w.yaw = file.integer<int16_t>();
    w.range = file.integer<int32_t>();
    for(auto &v : w.offset) {
      v = file.integer<int32_t>();
    }
    w.refire = file.integer<int16_t>();
  }
  file.require_end();
  return result;
}
void seek_tower(tower_state &s, vec3<int16_t> const &error, structure_weapon_world &world) {
  std::array inputs{std::clamp(int(error[0]) >> 3, -256, 256), -std::clamp(int(error[2]) >> 3, -256, 256)};
  std::array constexpr gain{2000, 2500};
  std::array constexpr limit{200, 800};
  std::array constexpr low{-4000, -32768};
  std::array constexpr high{4000, 32767};
  for(size_t i{0}; i < 2; ++i) {
    auto v = inputs[i];
    auto goal = fixed_multiply(fixed_multiply(std::abs(v), v, 8), gain[i], 8);
    s.rates[i] = approach(s.rates[i], goal, limit[i]).first;
    s.angles[i] = int16_t(std::clamp(int(wrap_word(s.angles[i] + s.rates[i])), low[i], high[i]));
    world.seek(int(i), uint16_t(s.angles[i]) >> 2);
  }
  world.pose();
}
void tick_tower(tower_state &s, tower_context const &c, random_state &random, structure_weapon_world &world) {
  auto select{[&](int id){
    if(s.target != id) {
      s.target = id;
      world.select(id);
    }
  }};
  s.retarget = countdown(s.retarget, c.delta);
  if(!s.retarget) {
    select(world.acquire(0x30, 0, c.heading));
    s.retarget = 10000;
  }
  structure_target t;
  if(s.target >= 0) {
    t = world.target(s.target);
  }
  auto range = s.target < 0 ? 0 : fast_distance(difference(c.world.translation, t.position));
  if(range > 60000) {
    select(-1);
  }
  if(s.flash_timer) {
    s.flash_timer = countdown(s.flash_timer, c.delta);
    if(!s.flash_timer) {
      s.cell = (s.cell + 1) % c.cells;
      s.flash_timer = s.cell ? c.flash_interval : 0;
    }
  }
  if(s.target < 0) {
    return;
  }
  auto point = aim_point(t);
  if(range < 40000 && c.armament != 2 && c.projectile_speed > 0 && t.speed) {
    auto distance =
        wrap_word(wrap_long(int64_t(wrap_word(range >> 3)) * int32_t(t.speed) * 8) / c.projectile_speed);
    point[0] = wrap_long(int64_t(point[0]) +
                         wrap_word(fixed_multiply(distance, model_cosine(t.heading + 16384), 14)));
    point[1] =
        wrap_long(int64_t(point[1]) + wrap_word(fixed_multiply(distance, model_cosine(t.heading), 14)));
  }
  // The two inverses are separate operations in the executable. Combining them
  // changes the fixed-point rounding, including the firing-window boundary.
  auto local = transform_point(transform_point(point, inverse_transform(c.world)),
                               inverse_transform(world.turret_frame()));
  auto horizontal = fast_distance_2d(local[0], local[1]);
  vec3<int16_t> error{direction_angle(horizontal ? horizontal : 1, local[2]), 0,
                      wrap_word(direction_angle(local[0] || local[1] ? local[0] : 1, local[1]) - 16384)};
  seek_tower(s, error, world);
  s.window = countdown(s.window, c.delta);
  if(!s.window) {
    s.open = !s.open;
    s.window = 10000;
  }
  s.refire = countdown(s.refire, c.delta);
  if(s.refire || !s.open || error[0] < -1000 || error[0] >= 1000 || error[2] < -1000 || error[2] >= 1000 ||
     range >= 40000) {
    return;
  }
  std::array<int, 2> barrels{300, -300};
  size_t count{2};
  if(c.armament == 2) {
    count = 1;
    if((random.next() & 31) != 0) {
      if((random.next() & 31) != 0) {
        return;
      }
      barrels[0] = -300;
    }
  }
  auto frame = compose_transforms(world.turret_frame(), c.world);
  auto angles = transform_angles(frame);
  for(size_t i{0}; i < count; ++i) {
    shot_request shot;
    shot.kind = c.armament == 2 ? shot_kind::rocket : shot_kind::bullet;
    shot.subtype = c.armament == 2 ? 0 : 2;
    shot.frame = frame;
    shot.frame.translation = transform_point({barrels[i], 400, 0}, frame);
    shot.angles = angles;
    world.fire(shot, s.target);
  }
  s.refire = 1500;
  s.flash_timer = 1;
}
void tick_transport(transport_state &s, transport_context const &c, random_state &random,
                    structure_weapon_world &world) {
  if(s.disarmed) {
    return;
  }
  s.disarmed = true;
  for(size_t i{1}; i < c.damage.size(); ++i) {
    if(c.damage[i] < c.maxima[i]) {
      s.disarmed = false;
    }
  }
  // A newly disarmed transport still completes this tick's station walk.
  for(size_t i{0}; i < 3; ++i) {
    auto &station{s.stations[i]};
    auto angles = c.angles;
    angles[2] = wrap_word(angles[2] + 0x1555 + int(i) * 0x5554);
    station.retarget = countdown(station.retarget, c.delta);
    if(!station.retarget) {
      station.target = world.acquire(0x10, 0x3000, angles[2]);
      station.retarget = 10000;
    }
    if(station.target < 0) {
      continue;
    }
    auto t = world.target(station.target);
    auto point = aim_point(t);
    auto range = fast_distance(difference(c.position, t.position));
    auto error = aim_angles(c.position, point);
    for(size_t axis{0}; axis < 3; ++axis) {
      error[axis] = wrap_word(error[axis] - angles[axis]);
    }
    for(size_t j{0}; j < 3; ++j) {
      auto part = 1 + 2 * i + (j != 0);
      if(c.damage[part] == c.maxima[part]) {
        continue;
      }
      auto &slot{station.slots[j]};
      auto const &w{c.weapons[j]};
      slot.window = countdown(slot.window, c.delta);
      if(!slot.window) {
        slot.open = !slot.open;
        slot.window = 5000 + random.bounded(5000);
      }
      slot.refire = countdown(slot.refire, c.delta);
      if(slot.refire || !slot.open || error[2] < -w.yaw || error[2] >= w.yaw || error[0] < -w.pitch ||
         error[0] >= w.pitch || range >= w.range) {
        continue;
      }
      auto position = rotate_vector(w.offset, rotation_transform({0, 0, angles[2]}));
      for(size_t axis{0}; axis < 3; ++axis) {
        position[axis] = wrap_long(int64_t(position[axis]) + c.position[axis]);
      }
      shot_request shot;
      shot.kind = j ? shot_kind::beam : shot_kind::rocket;
      shot.subtype = 3;
      shot.angles = j ? aim_angles(position, point) : angles;
      shot.frame = rotation_transform(shot.angles);
      shot.frame.translation = position;
      shot.range = c.beam_range;
      shot.power = c.beam_power;
      world.fire(shot, station.target);
      slot.refire = w.refire;
    }
  }
}
} // namespace earthsiege2

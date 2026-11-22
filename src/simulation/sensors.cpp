#include "sensors.h"
#include <algorithm>
#include "fixed_math.h"
namespace earthsiege2 {
namespace {
auto has_contact(sensor_unit const &a, int id)->bool {
  return std::ranges::find(a.contacts, id) != a.contacts.end();
}
void add_contact(sensor_unit &a, int id) {
  if(!has_contact(a, id)) {
    a.contacts.push_back(id);
  }
}
void activate(sensor_unit const &a, sensor_world &world) {
  if(a.action && !a.action_held) {
    world.engage(a.id);
  }
}
auto arc(sensor_unit const &a, int16_t bearing)->bool {
  return a.omnidirectional || static_cast<uint16_t>(bearing - a.heading + 0x3800) < 0x7000;
}
void decay(std::span<sensor_unit> objects, sensor_unit &a, random_state &random, sensor_world &world) {
  a.radar = false;
  for(auto &b : objects) {
    if(b.waiting || a.side == b.side || !has_contact(a, b.id)) {
      continue;
    }
    auto d = fast_distance_2d(wrap_long(int64_t(a.position[0]) - b.position[0]),
                              wrap_long(int64_t(a.position[1]) - b.position[1]));
    if(d > 100000 || !sensor_line_of_sight(a, b, random, world)) {
      std::erase(a.contacts, b.id);
      std::erase(b.contacts, a.id);
    }
  }
}
void sweep(std::span<sensor_unit> objects, sensor_unit &a, random_state &random, sensor_world &world) {
  for(auto &b : objects) {
    if(b.immobile || b.destroyed || b.waiting || b.side != 1) {
      continue;
    }
    auto distance = combat_distance(a, b);
    if(!(a.radar && b.radar) && (a.active || b.active) && distance < 200000 &&
       sensor_line_of_sight(a, b, random, world)) {
      if(b.active || distance < 140000) {
        world.sighted(a.id, b.id);
        b.radar = true;
      }
      if(a.active || distance < 140000) {
        a.radar = true;
      }
    }
    if(distance >= 80000) {
      continue;
    }
    if(has_contact(a, b.id) && has_contact(b, a.id)) {
      if(distance < 50000) {
        b.engaged = true;
        activate(a, world);
        a.engaged = true;
        activate(b, world);
      }
      continue;
    }
    auto heading = point_bearing(b.position, a.position);
    if(arc(a, wrap_word(heading + a.twist)) && sensor_line_of_sight(a, b, random, world)) {
      world.sighted(a.id, b.id);
      if(a.player) {
        add_contact(a, b.id);
      } else {
        share_contact(objects, a, b, world);
      }
    }
    if(arc(b, wrap_word(heading + b.twist + 32768)) && sensor_line_of_sight(a, b, random, world)) {
      share_contact(objects, b, a, world);
    }
  }
}
} // anonymous namespace
auto sensor_line_of_sight(sensor_unit &a, sensor_unit const &b, random_state &random, sensor_world &world)
->bool {
  if(!b.los_timer) {
    a.los_timer = wrap_word(5000 + random.bounded(1000));
    auto ah = a.shared_sight_transform && b.shared_sight_transform ? b.sight_height : a.sight_height;
    auto from = a.position;
    auto to = b.position;
    from[2] = wrap_long(int64_t(from[2]) + ah);
    to[2] = wrap_long(int64_t(to[2]) + b.sight_height);
    a.los.at(b.id) = world.clear_ray(from, to);
  }
  return a.los.at(b.id) != 0;
}
void share_contact(std::span<sensor_unit> objects, sensor_unit &a, sensor_unit &b, sensor_world &world) {
  if(a.side == b.side) {
    return;
  }
  for(auto &member : objects) {
    if(member.waiting || member.side != a.side) {
      continue;
    }
    auto distance = combat_distance(member, b);
    if(distance >= 100000) {
      continue;
    }
    add_contact(member, b.id);
    if(distance < 50000) {
      b.engaged = true;
      activate(member, world);
    }
  }
}
void tick_sensors(std::span<sensor_unit> objects, int16_t delta, random_state &random, sensor_world &world) {
  for(auto &a : objects) {
    if(a.waiting) {
      continue;
    }
    a.los_timer = countdown(a.los_timer, delta);
    a.decay_timer = countdown(a.decay_timer, delta);
    if(!a.decay_timer) {
      a.decay_timer = wrap_word(10000 + random.bounded(1000));
      decay(objects, a, random, world);
    }
  }
  sensor_unit *player{nullptr};
  for(auto &a : objects) {
    if(a.waiting || a.immobile || a.destroyed || a.side != 0) {
      continue;
    }
    if(a.player) {
      player = &a;
    } else {
      sweep(objects, a, random, world);
    }
  }
  if(player) {
    sweep(objects, *player, random, world);
  }
  for(auto &a : objects) {
    a.action_held = false;
  }
}
} // namespace earthsiege2

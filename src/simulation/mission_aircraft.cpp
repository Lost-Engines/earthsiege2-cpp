#include "mission_aircraft.h"
#include <algorithm>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
struct mission_aircraft::callbacks : aircraft_world {
  mission_aircraft &owner;
  size_t id;
  callbacks(mission_aircraft &m, size_t i)
    : owner{m},
      id{i} {}
  auto height(vec3<int32_t> const &p)->int32_t override {
    return owner.scene.ground.height_at(p[0], p[1]);
  }
  auto ray(model_transform const &frame, int32_t distance, int16_t radius)->bool override {
    projectile_ray shot;
    shot.frame = frame;
    shot.length = distance;
    shot.slack = radius;
    shot.armour = shot.shield = 8000;
    shot.effects = {11, 11, 11, 11, 0, 1, 4, 5, 0, 1, 4, 5};
    shot.owner = -1;
    return owner.combat.ray(shot, int(id)) != 0;
  }
  void damage(int16_t component, vec3<int32_t> const &p, int16_t armour, int16_t shield) override {
    owner.combat.airframe_contact(id, component, p, armour, shield);
    auto h = owner.combat.herc(id);
    auto &s{owner.states[id].status};
    s.health = h->health.components.active;
    s.dead = h->health.destroyed;
  }
  void debris(int16_t group, vec3<int32_t> const &p) override {
    owner.events.emit({combat_event_kind::debris, int(id), -1, group, p});
  }
  void sound_start(int code) override {
    owner.events.emit({combat_event_kind::sound_local, int(id), -1, code});
  }
  void sound_stop(int code) override {
    owner.events.emit({combat_event_kind::sound_stop, int(id), -1, code});
  }
  void sound_pitch(int code, uint16_t pitch) override {
    owner.events.emit({combat_event_kind::sound_pitch, int(id), int(pitch), code});
  }
  void sound_position(int code, vec3<int32_t> const &p) override {
    owner.events.emit({combat_event_kind::sound_position, int(id), -1, code, p});
  }
  void converge(int32_t range) override {
    if(auto h = owner.combat.herc(id)) {
      h->converge(range);
    }
  }
};
mission_aircraft::mission_aircraft(resource_store const &r, mission_scene &s, mission_combat &c,
                                   mission_rules &rules_, mission_ordnance &o, combat_events &e,
                                   uint16_t &counter)
    : scene{s},
      combat{c},
      rules{rules_},
      ordnance{o},
      events{e},
      jitter{counter},
      states(s.actors.size()) {
  for(auto const &u : combat.ordered_units()) {
    auto id = size_t(u.id);
    auto const &a{scene.actors[id]};
    auto h = combat.herc(id);
    bool flyer = a.kind == actor_kind::flyer;
    if(!flyer && (!h || !h->profile().field(78))) {
      continue;
    }
    auto name = std::filesystem::path(a.model).stem().string();
    auto fm = "fm/" + name + ".fm";
    if(!r.find(fm)) {
      continue;                                                                // HOVTANK and DROPSHIP have no flight data in retail.
    }
    auto &v{states[id]};
    v.flight = std::make_unique<flight_controller>(read_flight_parameters(r.read(fm)),
                                                   vec3<int16_t>{a.pitch, a.roll, a.heading}, a.position,
                                                   1000, flyer ? 512 : 0);
    if(flyer) {
      binary_reader data{r.read("dat/" + name + ".dat"), "flyer type"};
      std::array<int16_t, 9> fields{};
      for(auto &f : fields) {
        f = data.integer<int16_t>();
      }
      v.controls.nominal = fields[2];
      v.controls.bank_limit = fields[7];
      install(id, aircraft_state::deciding);
    }
    pull(id);
  }
}
void mission_aircraft::pull(size_t id) {
  auto &v{states[id]};
  auto &f{v.flight->state()};
  auto const &a{scene.actors[id]};
  f.position = a.position;
  f.angles = {a.pitch, a.roll, a.heading};
  auto &s{v.status};
  auto const &u{combat.unit(id)};
  s.dead = u.destroyed;
  s.immobile = u.immobile;
  s.player = u.player;
  if(auto h = combat.herc(id)) {
    s.health = h->health.components.active;
  }
  auto &c{v.controls};
  c.position = f.position;
  c.angles = f.angles;
  c.rates = f.rates;
  c.bank_rate = f.bank_rate;
  c.delta = delta;
  c.speed = wrap_word(fixed_multiply(1000, c.nominal, 10));
  c.ground = scene.ground.height_at(a.position[0], a.position[1]);
}
void mission_aircraft::publish(size_t id) {
  auto &v{states[id]};
  auto const &f{v.flight->state()};
  auto &a{scene.actors[id]};
  a.position = f.position;
  a.pitch = f.angles[0];
  a.roll = f.angles[1];
  a.heading = f.angles[2];
  if(auto h = combat.herc(id)) {
    h->health.immobile = v.status.immobile;
    h->travel_speed = world_travel_speed(f.body[1], true);
  }
  combat.refresh();
}
void mission_aircraft::install(size_t id, aircraft_state state_) {
  auto &v{states[id]};
  v.sweep = 0;
  v.controls.missile = 0;
  v.brain.install(behaviour_family::aircraft, int16_t(state_), jitter);
  combat.unit(id).committed = descriptor(behaviour_family::aircraft, int16_t(state_)).mask & 2;
}
void mission_aircraft::killed(size_t id) {
  if(!flies(id)) {
    return;
  }
  auto &v{states[id]};
  install(id, aircraft_state::dead);
  if(v.status.heard) {
    events.emit({combat_event_kind::sound_stop, int(id), -1, 49});
  }
  v.status.heard = false;
}
void mission_aircraft::select(size_t id) {
  auto &u{combat.unit(id)};
  if(auto state_ = initial_aircraft_state(u.order_verb, u.unarmed)) {
    install(id, *state_);
  }
}
void mission_aircraft::orders_changed(size_t group) {
  for(auto id : scene.groups.at(group).actors) {
    if(scene.actors[id].kind == actor_kind::flyer && flies(id) && !combat.unit(id).destroyed) {
      select(id);
    }
  }
}
void mission_aircraft::move(size_t id, int16_t step) {
  if(!flies(id)) {
    return;
  }
  delta = step;
  pull(id);
  auto &v{states[id]};
  std::optional<vec3<int32_t>> aim;
  auto t = combat.unit(id).target;
  if(t >= 0) {
    aim = scene.actors.at(t).position;
  }
  callbacks world{*this, id};
  move_aircraft(v.flight->state(), v.status, step, scene.actors[id].kind == actor_kind::flyer, listener, aim,
                world);
  publish(id);
}
void mission_aircraft::control(size_t id, std::array<int32_t, 4> const &axes, int16_t step) {
  if(!flies(id)) {
    return;
  }
  delta = step;
  pull(id);
  auto &v{states[id]};
  std::array<bool, 4> damage{};
  if(combat.herc(id)) {
    std::array<size_t, 4> constexpr components{7, 8, 4, 5};
    for(size_t i{0}; i < 4; ++i) {
      damage[i] = !v.status.health.at(components[i]);
    }
  }
  v.flight->control(axes, damage, step, lever, v.controls.ground);
  publish(id);
}
auto mission_aircraft::leader(size_t id) const->std::optional<size_t> {
  auto const &g{scene.groups.at(scene.actors.at(id).group)};
  return g.actors.empty() ? std::nullopt : std::optional<size_t>{g.actors.front()};
}
auto mission_aircraft::target(size_t id) const->flyer_target {
  auto const &a{scene.actors.at(id)};
  int16_t speed{0};
  if(auto h = combat.herc(id)) {
    speed = h->travel_speed;
  } else if(a.kind == actor_kind::flyer) {
    speed = states[id].controls.speed;
  }
  return {a.position, a.heading, speed, 0};
}
void mission_aircraft::follow(size_t id) {
  auto &v{states[id]};
  auto &s{v.controls};
  auto group = size_t(scene.actors[id].group);
  auto lead = leader(id);
  int16_t turn{0};
  if(lead == id) {
    auto cursor = rules.group(group).cursor;
    auto ahead = rules.waypoint(group, int(cursor) + 1);
    auto point = ahead ? ahead : rules.waypoint(group, cursor);
    if(point) {
      if(ahead && fast_distance_2d((*point)[0] - s.position[0], (*point)[1] - s.position[1]) < 15000) {
        rules.advance_route(group);
      }
      turn = wrap_word(fixed_multiply(wrap_word(point_bearing(*point, s.position) - s.angles[2]), 28000, 16));
    }
    s.formation_throttle = 180;
    control(id, flyer_steer(s, turn, flyer_altitude(s, 30000)), delta);
  } else if(lead) {
    auto l = target(*lead);
    auto point = l.position;
    auto offset = rules.formation_offset(id);
    auto cosine = model_cosine(l.heading);
    point[0] =
        wrap_long(int64_t(point[0]) + wrap_word((int64_t(8192) * model_cosine(l.heading + 16384)) >> 14));
    point[1] = wrap_long(int64_t(point[1]) + wrap_word((int64_t(8192) * cosine) >> 14));
    auto const &leader_actor{scene.actors[*lead]};
    auto frame = rotation_transform({leader_actor.pitch, leader_actor.roll, leader_actor.heading});
    auto formed = rotate_vector({offset[0], offset[1], 0}, frame);
    point[0] = wrap_long(int64_t(point[0]) + formed[0]);
    point[1] = wrap_long(int64_t(point[1]) + formed[1]);
    point[2] = wrap_long(int64_t(point[2]) + offset[2]);
    vec3<int32_t> difference;
    for(size_t i{0}; i < 3; ++i) {
      difference[i] = wrap_long(int64_t(point[i]) - s.position[i]);
    }
    auto distance = fast_distance(difference);
    turn = wrap_word(point_bearing(point, s.position) - s.angles[2]);
    bool aligned = uint16_t(s.angles[2] - l.heading + 16384) < 32768;
    if(aligned && uint16_t(turn + 16384) > 32767 && distance < 10000) {
      turn = wrap_word(-32768 - turn);
    }
    if(distance > 15000) {
      s.formation_throttle = 256;
    } else {
      l.speed = states[*lead].controls.nominal;
      s.formation_throttle = flyer_formation_throttle(s, l, wrap_word(distance), turn);
    }
    control(id, flyer_steer(s, turn, flyer_altitude(s, 30000), &l), delta);
  }
}
void mission_aircraft::engage(size_t id, int t) {
  combat.select_target(id, t);
  install(id, aircraft_state::attacking);
  if(leader(id) != id) {
    return;
  }
  for(auto other : scene.groups[scene.actors[id].group].actors) {
    if(other != id && scene.actors[other].kind == actor_kind::flyer && flies(other) &&
       !combat.unit(other).destroyed) {
      engage(other, t);
    }
  }
}
auto mission_aircraft::think(size_t id)->bool {
  auto &v{states[id]};
  auto state_ = aircraft_state(v.brain.index);
  if(state_ == aircraft_state::attacking) {
    auto t = combat.unit(id).target;
    if(t < 0 || combat.unit(t).destroyed || (combat.herc(t) && combat.unit(t).immobile)) {
      return true;
    }
    if(leader(id) != id) {
      follow(id);
      return false;
    }
    auto result = flyer_attack(v.controls, target(t), combat.catalog.projectiles.at(2).speed);
    for(auto &shot : result.shots) {
      shot.owner = int(id);
      if(shot.kind == shot_kind::bullet) {
        shot.speed = v.controls.speed;
      }
    }
    ordnance.fire(result.shots);
    control(id, result.axes, delta);
    return false;
  }
  if(state_ != aircraft_state::patrolling && state_ != aircraft_state::search_destroy &&
     state_ != aircraft_state::scouting) {
    return false;
  }
  follow(id);
  if(state_ == aircraft_state::scouting || leader(id) != id) {
    return false;
  }
  v.sweep = countdown(v.sweep, delta);
  if(v.sweep) {
    return false;
  }
  v.sweep = 10000;
  std::vector<combatant> objects;
  for(auto const &u : combat.ordered_units()) {
    if(!u.waiting) {
      objects.push_back(u);
    }
  }
  auto selected = combat.player() ? combat.unit(*combat.player()).target : -1;
  auto found = acquire_target(objects, combat.unit(id), state_ == aircraft_state::patrolling ? 0x10 : 0x11, 0,
                              scene.random, 0, selected)
                   .winner;
  if(found >= 0 &&
     (state_ != aircraft_state::search_destroy || rules.is_order_target(scene.actors[id].group, found))) {
    engage(id, found);
  }
  return false;
}
void mission_aircraft::tick(size_t id, int16_t step) {
  if(!flies(id) || scene.actors[id].kind != actor_kind::flyer || scene.actors[id].waiting) {
    return;
  }
  delta = step;
  pull(id);
  auto &v{states[id]};
  if(combat.unit(id).destroyed && v.brain.index != int16_t(aircraft_state::dead)) {
    killed(id);
  }
  struct driver : behaviour_driver {
    mission_aircraft &owner;
    size_t id;
    driver(mission_aircraft &o, size_t i)
      : owner{o},
        id{i} {}
    void reassess(behaviour &) override {
      owner.select(id);
    }
    void move(behaviour &) override {
      owner.move(id, owner.delta);
      owner.pull(id);
    }
    auto think(behaviour &)->bool override {
      return owner.think(id);
    }
  } d{*this, id};
  tick_behaviour(v.brain, v.suppressed, step, d);
}
} // namespace earthsiege2

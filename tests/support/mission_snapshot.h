#pragma once
#include <algorithm>
#include <map>
#include <string>
#include "simulation/mission_runtime.h"
namespace earthsiege2::fixture {
using mission_snapshot = std::map<std::string, std::vector<int32_t>>;
// Named fields interpreted independently from original-process memory captures.
inline auto capture_mission(mission_scene const &scene, mission_runtime &world)->mission_snapshot {
  mission_snapshot out;
  auto field{[&](std::string const &key, int32_t value){out[key] = {value};}};
  auto array{[&](std::string const &key, auto const &values){
    auto &v{out[key]};
    for(auto x : values) {
      v.push_back(int32_t(x));
    }
  }};
  auto const units = world.combat().ordered_units();
  std::map<int, int> ids;
  for(size_t i{0}; i < units.size(); ++i) {
    ids[int(units[i].id)] = int(i);
  }
  auto identity{[&](int id){
    auto it = ids.find(id);
    return it == ids.end() ? -1 : it->second;
  }};
  field("tick", int32_t(world.tick_count()));
  auto const &rng{scene.random.snapshot()};
  array("rng", rng.words);
  out["rng"].push_back(rng.first);
  out["rng"].push_back(rng.second);
  array("flags", world.flags);
  auto line = world.motion().firing_line();
  field("firing_line/size", int32_t(line.size()));
  for(size_t i{0}; i < line.size(); ++i) {
    array("firing_line/" + std::to_string(i), line[i]);
  }
  auto debris = world.effects().debris();
  field("debris/size", int32_t(debris.size()));
  for(size_t i{0}; i < debris.size(); ++i) {
    auto key = "debris/" + std::to_string(i) + "/";
    auto const &e{debris[i]};
    auto const &s{e.state};
    field(key + "pending", e.pending);
    array(key + "position", s.position);
    array(key + "angles", s.angles);
    array(key + "velocity", s.velocity);
    field(key + "radius", s.radius);
    field(key + "child", s.child);
    field(key + "effect", s.death_effect);
    field(key + "spin", s.spin);
    field(key + "timer", s.timer);
  }
  for(auto pool : {5, 8}) {
    std::string name = pool == 5 ? "explosions" : "fires";
    int count{0};
    for(auto const &e : world.effects().snapshots()) {
      if(e.pool != pool) continue;
      auto key = name + "/" + std::to_string(count++) + "/";
      field(key + "pending", e.pending);
      field(key + "owner", identity(e.owner));
      field(key + "tag", e.tag);
      field(key + "frame", e.frame);
      field(key + "timer", e.timer);
      field(key + "radius", e.radius);
      array(key + "position", e.position);
      if(pool == 5) {
        field(key + "type", e.type);
      } else {
        field(key + "loops", e.loops);
      }
    }
    field(name + "/size", count);
  }
  field("objects/size", int32_t(units.size()));
  for(size_t i{0}; i < units.size(); ++i) {
    auto const &u{units[i]};
    auto const &a{scene.actors[u.id]};
    auto key = "objects/" + std::to_string(i) + "/";
    field(key + "kind", int(a.kind));
    field(key + "group", a.group);
    array(key + "position", a.position);
    array(key + "angles", std::array{a.pitch, a.roll, a.heading});
    field(key + "player", u.player);
    field(key + "target", identity(u.target));
    field(key + "destroyed", u.destroyed);
    field(key + "immobile", u.immobile);
    field(key + "engaged", u.engaged);
    field(key + "waiting", u.waiting);
    field(key + "radar", u.radar);
    field(key + "active", u.active);
    field(key + "action_held", u.action_held);
    field(key + "los_timer", u.los_timer);
    field(key + "decay_timer", u.decay_timer);
    for(auto const &other : units) {
      out[key + "contacts"].push_back(std::ranges::find(u.contacts, int(other.id)) != u.contacts.end());
      out[key + "los"].push_back(u.los.at(other.id));
    }
    if(a.kind != actor_kind::structure) {
      auto const &b{a.kind == actor_kind::herc ? world.ai().state(u.id).policy.brain
                                                 : world.aircraft().state(u.id).brain};
      field(key + "state", b.index);
      field(key + "countdown", b.countdown);
      field(key + "state_ticks", b.elapsed);
    }
    if(a.kind == actor_kind::herc && world.aircraft().flies(u.id)) {
      auto const &f{world.aircraft().state(u.id).flight->state()};
      array(key + "flight/body", f.body);
      array(key + "flight/world", f.world);
      array(key + "flight/rates", f.rates);
      field(key + "flight/throttle", f.throttle);
      field(key + "flight/bank_rate", f.bank_rate);
      array(key + "flight/inverse", f.inverse.basis);
      for(auto x : f.inverse.translation) {
        out[key + "flight/inverse"].push_back(x);
      }
    }
    if(a.kind == actor_kind::herc) {
      auto walker = world.motion().walker(u.id);
      field(key + "speed", walker ? walker->state().speed : 0);
      field(key + "twist", u.twist);
    }
    if(auto h = world.combat().herc(u.id)) {
      auto const &t{u.player ? world.pilot().turret() : world.ai().state(u.id).torso->state};
      array(key + "turret", std::array{t.twist_rate, t.pitch_rate, t.twist, t.pitch});
      auto nodes = world.combat().model(u.id).pose->transforms();
      field(key + "nodes/size", int32_t(nodes.size()));
      for(size_t j{0}; j < nodes.size(); ++j) {
        auto n = key + "nodes/" + std::to_string(j);
        array(n, nodes[j].basis);
        for(auto x : nodes[j].translation) {
          out[n].push_back(x);
        }
      }
      field(key + "components/size", 3);
      array(key + "components/0", h->health.components.main);
      array(key + "components/1", h->health.components.internals);
      array(key + "components/2", h->health.components.active);
      field(key + "power", h->power.pool);
      auto const &s{h->health.shields};
      array(key + "shields", std::array{s.front, s.rear, s.balance, s.capacity, s.original});
      array(key + "lock_timers", h->power.timers);
      array(key + "locks", h->power.locks);
      field(key + "weapons/size", int32_t(h->weapons.size()));
      for(size_t j{0}; j < h->weapons.size(); ++j) {
        auto const &w{h->weapons[j]};
        auto k = key + "weapons/" + std::to_string(j);
        if(!w.id || w.id == 27) {
          field(k, -1);
          continue;
        }
        field(k + "/refire", w.refire);
        field(k + "/destroyed", w.destroyed);
        field(k + "/recent", w.recent);
        if(!equipment_pod(w.id)) {
          field(k + "/supply", ammunition_weapon(w.id) ? w.rounds : w.charge);
        }
      }
      if(u.player) {
        field(key + "selected", h->power.selected);
      }
    }
  }
  size_t shots{0};
  for(auto id = world.ordnance().oldest(); id; id = world.ordnance().newer(*id)) {
    auto const &entry{world.ordnance().entry(*id)};
    auto key = "projectiles/" + std::to_string(shots++) + "/";
    field(key + "pending", entry.pending);
    field(key + "kind", entry.state.index());
    std::visit(
        [&](auto const &s){
          field(key + "subtype", s.subtype);
          field(key + "owner", identity(s.owner));
          array(key + "position", s.position);
          if constexpr(!std::is_same_v<std::decay_t<decltype(s)>, beam_tracer>) {
            array(key + "angles", s.angles);
            field(key + "speed", s.speed);
            field(key + "age", s.age);
            field(key + "timer", s.timer);
            field(key + "target", identity(s.target));
            if constexpr(std::is_same_v<std::decay_t<decltype(s)>, bullet_state>) {
              field(key + "power", s.power);
            } else {
              if(s.target >= 0) {
                field(key + "component", s.component);
              }
              field(key + "beep", s.beep);
            }
          }
        },
        entry.state);
  }
  field("projectiles/size", int32_t(shots));
  return out;
}
} // namespace earthsiege2::fixture

#include "mission_ordnance.h"
#include <algorithm>
namespace earthsiege2 {
struct mission_ordnance::callbacks : projectile_world {
  struct beam_callbacks : beam_world {
    mission_ordnance &m;
    explicit beam_callbacks(mission_ordnance &m) : m{m} {}
    auto hit(projectile_ray const &r)->int32_t override {
      return m.combat.ray(r);
    }
    void sound(int type, vec3<int32_t> const &p) override {
      m.sound(type, p);
    }
  } beam;
  mission_ordnance &m;
  explicit callbacks(mission_ordnance &m)
    : beam{m},
      m{m} {}
  auto hit(projectile_ray const &r)->bool override {
    return m.combat.ray(r) != 0;
  }
  void blast(vec3<int32_t> const &p, int32_t radius, int16_t damage, int owner, int excluded) override {
    m.combat.explosion(p, radius, damage, owner, excluded);
  }
  void sound(int type, vec3<int32_t> const &p) override {
    m.sound(type, p);
  }
  void beep(int type) override {
    m.events.emit({combat_event_kind::sound_local, m.source, -1, type, {}});
  }
};
mission_ordnance::mission_ordnance(resource_store const &r, mission_scene &s, mission_combat &c,
                                   combat_events &e)
    : scene{s},
      combat{c},
      events{e},
      bullets{read_bullet_types(r.read("dat/bullets.dat"))},
      rockets{read_rocket_types(r.read("dat/rockets.dat"))},
      beams{read_beam_types(r.read("dat/beam.dat"))},
      bullet_models{read_model(r.read("dts/bullets.dts"))},
      rocket_models{read_model(r.read("dts/rockets.dts"))} {}
auto mission_ordnance::counts(bool rocket, int16_t subtype) const->std::span<int16_t const> {
  auto const &part{rocket ? rocket_models.roots.at(rockets.at(subtype).shape)
                            : bullet_models.roots.at(bullets.at(subtype).shape)};
  return std::get<shape_part>(part.content).cell_frame_counts;
}
void mission_ordnance::sound(int type, vec3<int32_t> const &p) {
  events.emit({combat_event_kind::sound, source, -1, type, p});
}
auto mission_ordnance::allocate(ordnance_state state)->size_t {
  size_t id = free.empty() ? slots.size() : free.back();
  if(id == slots.size()) {
    slots.push_back(std::make_unique<ordnance_entry>());
  } else {
    free.pop_back();
  }
  auto &e{*slots[id]};
  e.state = std::move(state);
  e.pending = false;
  e.serial = sequence++;
  e.previous = last;
  e.next.reset();
  if(last) {
    slots[*last]->next = id;
  } else {
    first = id;
  }
  last = id;
  return id;
}
auto mission_ordnance::entries() const->std::vector<size_t> {
  std::vector<size_t> result;
  for(auto id = first; id; id = slots[*id]->next) {
    if(!slots[*id]->pending) {
      result.push_back(*id);
    }
  }
  return result;
}
auto mission_ordnance::active_count() const->size_t {
  return entries().size();
}
void mission_ordnance::fire(std::span<shot_request const> requests) {
  callbacks cb{*this};
  for(auto const &r : requests) {
    source = r.owner;
    auto const *owner = r.owner >= 0 ? &combat.unit(r.owner) : nullptr;
    int target = owner ? owner->target : -1;
    bool player = owner && owner->player;
    if(r.kind == shot_kind::beam) {
      auto frame = r.frame;
      for(auto &tracer : fire_beam(r.subtype, frame, r.range, r.power, r.owner, beams.at(r.subtype),
                                   combat.catalog.projectiles.at(r.projectile), scene.random, cb.beam)) {
        allocate(std::move(tracer));
      }
    } else if(r.kind == shot_kind::rocket) {
      bool lock{false};
      if(auto h = r.owner >= 0 ? combat.herc(r.owner) : nullptr) {
        lock = h->power.locks.at(r.subtype);
      }
      int16_t component{-1};
      if(target >= 0) {
        std::vector<rocket_component> components;
        auto points = combat.rocket_components(target);
        for(auto const &p : points) {
          components.push_back(p);
        }
        component = nearest_rocket_component(r.frame.translation, r.angles, components);
      }
      std::array<int16_t, 3> recycled{};
      if(!free.empty()) {
        auto const &entry{*slots[free.back()]};
        recycled[2] = entry.rocket_beep;
        // A bullet stores its target pointer across the rocket timer word.
        // Do not turn those address bits into a new rocket animation delay.
        // Retain the timer only when the previous occupant was a rocket.
        if(auto old = std::get_if<rocket_state>(&entry.state)) {
          recycled[0] = old->timer;
          recycled[1] = old->component;
        }
      }
      auto state = spawn_rocket(r.subtype, r.frame.translation, r.angles, r.speed, player, lock, target,
                                owner ? int(owner->kind) : -1, r.owner, rockets.at(r.subtype),
                                combat.catalog.projectiles, counts(true, r.subtype), component, recycled, cb);
      auto id = allocate(std::move(state));
      if(player) {
        player_missile = id;
      }
    } else {
      auto power = r.kind == shot_kind::powered ? std::optional<int16_t>{r.power} : std::nullopt;
      // Shot requests carry the owner's world travel speed, already converted
      // from a walker's speed scalar. The constructor's conversion is bypassed.
      allocate(spawn_bullet(r.subtype, r.frame.translation, r.angles, power, r.speed, true, target, r.owner,
                            bullets.at(r.subtype), combat.catalog.projectiles, counts(false, r.subtype),
                            scene.random, cb));
    }
  }
  source = -1;
}
auto mission_ordnance::tick(size_t id, int16_t delta, int difficulty, rocket_input &input,
                            vec3<int32_t> const &camera)->bool {
  auto &e{*slots.at(id)};
  if(e.pending) {
    return false;
  }
  callbacks cb{*this};
  return std::visit(
      [&](auto &s)->bool {
        source = s.owner;
        if constexpr(std::is_same_v<std::decay_t<decltype(s)>, beam_tracer>) {
          return tick_beam(s, delta);
        } else {
          auto const &p{combat.catalog.projectiles.at(s.projectile)};
          if constexpr(std::is_same_v<std::decay_t<decltype(s)>, bullet_state>) {
            projectile_target t;
            if(s.target >= 0) {
              t.origin = combat.unit(s.target).position;
              t.aim = combat.target_point(s.target);
            }
            return tick_bullet(s, bullets.at(s.subtype), p, counts(false, s.subtype), delta, difficulty,
                               s.owner < 0 ? 0 : combat.unit(s.owner).side, t, cb);
          } else {
            rocket_context c;
            c.camera = camera;
            if(s.owner >= 0) {
              auto const &u{combat.unit(s.owner)};
              c.player = u.player;
              c.selected = u.target;
              if(auto h = combat.herc(s.owner)) {
                c.spoof = h->power.spoofed;
              }
            }
            if(s.target >= 0) {
              c.emitting = combat.unit(s.target).active;
              if(auto h = combat.herc(s.target)) {
                c.jamming = h->power.own_jammer;
              }
              c.aim = s.component >= 0 ? combat.component_point(s.target, s.component)
                                       : combat.target_point(s.target);
            }
            s.tracked = player_missile == id;
            auto done =
                tick_rocket(s, rockets.at(s.subtype), p, counts(true, s.subtype), delta, c, input, cb);
            e.rocket_beep = s.beep;
            missile_strike = missile_strike || s.strike;
            if(done && s.latched[0]) {
              trigger_latched = true;
            }
            return done;
          }
        }
      },
      e.state);
}
void mission_ordnance::defer_remove(size_t id) {
  slots.at(id)->pending = true;
}
void mission_ordnance::flush() {
  for(auto id = first; id;) {
    auto &e{*slots[*id]};
    auto next = e.next;
    if(e.pending) {
      if(e.previous) {
        slots[*e.previous]->next = e.next;
      } else {
        first = e.next;
      }
      if(e.next) {
        slots[*e.next]->previous = e.previous;
      } else {
        last = e.previous;
      }
      e.next.reset();
      e.previous.reset();
      free.push_back(*id);
    }
    id = next;
  }
}
auto mission_ordnance::shape(ordnance_entry const &e) const->model_part const & {
  return std::visit(
      [&](auto const &s)->model_part const & {
        using type = std::decay_t<decltype(s)>;
        if constexpr(std::is_same_v<type, bullet_state>) {
          return bullet_models.roots.at(bullets.at(s.subtype).shape);
        } else if constexpr(std::is_same_v<type, rocket_state>) {
          return rocket_models.roots.at(rockets.at(s.subtype).shape);
        } else {
          throw std::runtime_error{"beam has no model shape"};
        }
      },
      e.state);
}
} // namespace earthsiege2

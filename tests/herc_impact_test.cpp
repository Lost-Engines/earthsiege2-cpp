#include <cstdlib>
#include <iostream>
#include <memory>
#include "resources/resource_store.h"
#include "simulation/herc_impact.h"
#include "support/combat_fixture.h"
using earthsiege2::binary_reader;
using earthsiege2::blast_herc;
using earthsiege2::component_hit;
using earthsiege2::damage_effects;
using earthsiege2::damage_table;
using earthsiege2::herc_health_state;
using earthsiege2::herc_impact_context;
using earthsiege2::herc_impact_state;
using earthsiege2::herc_impact_world;
using earthsiege2::hit_herc;
using earthsiege2::intersect_shield;
using earthsiege2::model_transform;
using earthsiege2::projectile_ray;
using earthsiege2::random_state;
using earthsiege2::read_damage_table;
using earthsiege2::read_file;
using earthsiege2::resource_store;
using earthsiege2::shield_state;
using earthsiege2::vec3;
namespace {
using event = std::pair<int, std::vector<int32_t>>;
struct world final : herc_impact_world, damage_effects {
  herc_health_state *health{nullptr};
  damage_table const *table{nullptr};
  random_state *random{nullptr};
  std::vector<vec3<int32_t>> points;
  std::optional<component_hit> selected;
  bool available{false};
  std::vector<event> events;
  std::vector<int16_t> destroyed_components;
  auto component_position(size_t i)->vec3<int32_t> override {
    auto p = points.at(i);
    events.push_back({1, {int32_t(i), p[0], p[1], p[2]}});
    return p;
  }
  void damage(size_t i, int16_t amount, int attacker) override {
    events.push_back({0, {int32_t(i), amount, attacker != -1}});
    health->components.apply(*table, i, amount, *random, *this);
  }
  auto collision(projectile_ray const &)->std::optional<component_hit> override {
    events.push_back({2, {}});
    return selected;
  }
  auto effect_available()->bool override {
    return available;
  }
  void effect(int16_t id, vec3<int32_t> const &p) override {
    events.push_back({3, {id, p[0], p[1], p[2], 1, 1}});
  }
  void message(int id) override {
    events.push_back({4, {id}});
  }
  void shake() override {
    events.push_back({5, {}});
  }
  void debris(int group, vec3<int32_t> const &p) override {
    events.push_back({6, {group, p[0], p[1], p[2]}});
  }
  void destroyed(size_t i, bool &) override {
    destroyed_components.push_back(int16_t(i));
  }
};
auto frame(binary_reader &f)->model_transform {
  model_transform t;
  for(auto &v : t.basis) {
    v = f.integer<int16_t>();
  }
  t.type = f.integer<uint8_t>();
  t.flags = f.integer<uint8_t>();
  for(auto &v : t.translation) {
    v = f.integer<int32_t>();
  }
  return t;
}
auto random(binary_reader &f)->random_state {
  random_state::state s;
  for(auto &v : s.words) {
    v = f.integer<uint16_t>();
  }
  s.first = f.integer<uint8_t>();
  s.second = f.integer<uint8_t>();
  return random_state{s};
}
void shield(binary_reader &f, shield_state &s) {
  for(auto *v : {&s.front, &s.rear, &s.balance, &s.capacity, &s.original}) {
    *v = f.integer<int16_t>();
  }
}
void status(binary_reader &f, herc_health_state &h, herc_impact_state &s) {
  shield(f, h.shields);
  h.radar = f.integer<uint8_t>();
  s.silence = f.integer<int16_t>();
  s.shields_down = f.integer<uint8_t>();
  s.rating_valid = f.integer<uint8_t>();
  s.damage_total = f.integer<int32_t>();
  for(auto *a : {&h.components.main, &h.components.internals, &h.components.active}) {
    if(f.integer<uint16_t>() != a->size()) {
      f.fail("health array length");
    }
    for(auto &v : *a) {
      v = f.integer<int16_t>();
    }
  }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original impact fixture"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "HERC impacts"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2IMP01") {
      f.fail("magic");
    }
    auto table_count = f.integer<uint16_t>();
    std::vector<damage_table> tables;
    for(size_t i{0}; i < table_count; ++i) {
      auto name = f.take(f.integer<uint8_t>());
      tables.push_back(read_damage_table(
          resources.read(std::string{reinterpret_cast<char const *>(name.data()), name.size()})));
    }
    auto records = f.integer<uint32_t>();
    size_t shields{0};
    size_t blasts{0};
    size_t hits{0};
    size_t effects{0};
    size_t destroyed{0};
    std::unique_ptr<herc_health_state> h;
    herc_impact_state s;
    herc_impact_context c;
    std::optional<random_state> rng;
    world w;
    for(size_t i{0}; i < records; ++i) {
      auto where = "record " + std::to_string(i);
      auto check{[&](int64_t a, int64_t b, std::string const &what){
        if(a != b) {
          f.fail(where + " " + what + ": got " + std::to_string(a) + " expected " + std::to_string(b));
        }
      }};
      auto kind = f.integer<uint8_t>();
      if(kind == 0) {
        w.table = &tables.at(f.integer<uint8_t>());
        h = std::make_unique<herc_health_state>(*w.table);
        w.health = h.get();
        for(auto &v : h->position) {
          v = f.integer<int32_t>();
        }
        for(auto &v : c.angles) {
          v = f.integer<int16_t>();
        }
        c.height = f.integer<int16_t>();
        c.radius = f.integer<int16_t>();
        c.player = f.integer<uint8_t>();
        w.available = f.integer<uint8_t>();
        w.points.resize(f.integer<uint8_t>());
        for(auto &p : w.points) {
          for(auto &v : p) {
            v = f.integer<int32_t>();
          }
        }
        status(f, *h, s);
        rng = random(f);
        w.random = &*rng;
        continue;
      }
      if(kind == 1) {
        auto transform = frame(f);
        auto length = f.integer<int32_t>();
        auto remaining = f.integer<int16_t>();
        auto distance = intersect_shield(h->shields, transform, length, c.height, c.radius, remaining);
        check(distance, f.integer<int32_t>(), "shield distance");
        check(remaining, f.integer<int16_t>(), "remaining damage");
        shield_state expected;
        shield(f, expected);
        if(h->shields != expected) {
          f.fail(where + " shield contents");
        }
        ++shields;
        continue;
      }
      w.events.clear();
      w.destroyed_components.clear();
      if(kind == 2) {
        auto amount = f.integer<int16_t>();
        vec3<int32_t> centre;
        for(auto &v : centre) {
          v = f.integer<int32_t>();
        }
        auto radius = f.integer<int16_t>();
        bool owner = f.integer<uint8_t>();
        blast_herc(*h, c, amount, centre, radius, owner ? 0 : -1, *rng, w);
        ++blasts;
      } else {
        projectile_ray ray;
        ray.frame = frame(f);
        ray.length = f.integer<int32_t>();
        ray.slack = f.integer<int16_t>();
        ray.armour = f.integer<int16_t>();
        ray.shield = f.integer<int16_t>();
        ray.splash = f.integer<int16_t>();
        ray.shot_type = f.integer<int16_t>();
        auto distance = f.integer<int32_t>();
        auto index = f.integer<int16_t>();
        w.selected = index < 0 ? std::nullopt : std::optional<component_hit>{{distance, index}};
        ray.owner = f.integer<uint8_t>() ? 0 : -1;
        for(size_t j{0}; j < ray.effects.size(); ++j) {
          ray.effects[j] = int16_t(j);
        }
        auto result = hit_herc(*h, *w.table, s, c, ray, *rng, w);
        check(result, f.integer<int32_t>(), "body distance");
        ++hits;
      }
      herc_health_state expected{*w.table};
      herc_impact_state expected_status;
      status(f, expected, expected_status);
      if(h->shields != expected.shields || h->radar != expected.radar ||
         s.silence != expected_status.silence || s.shields_down != expected_status.shields_down ||
         s.rating_valid != expected_status.rating_valid || s.damage_total != expected_status.damage_total) {
        f.fail(where + " HERC status");
      }
      if(h->components.main != expected.components.main ||
         h->components.internals != expected.components.internals ||
         h->components.active != expected.components.active) {
        f.fail(where + " component health");
      }
      auto count = f.integer<uint16_t>();
      check(w.events.size(), count, "effect count");
      effects += count;
      for(auto const &[id, values] : w.events) {
        check(id, f.integer<uint8_t>(), "effect kind");
        check(values.size(), f.integer<uint8_t>(), "effect arguments");
        for(auto v : values) {
          check(v, f.integer<int32_t>(), "effect argument");
        }
      }
      auto dead = f.integer<uint16_t>();
      check(w.destroyed_components.size(), dead, "destructions");
      destroyed += dead;
      for(auto v : w.destroyed_components) {
        check(v, f.integer<int16_t>(), "destroyed component");
      }
      earthsiege2::fixture::random_matches(f, *rng);
    }
    f.require_end();
    std::cout << shields << " original shield intersections, " << blasts << " HERC blasts and " << hits
              << " body hits match (" << effects << " ordered effects, " << destroyed << " destructions)\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

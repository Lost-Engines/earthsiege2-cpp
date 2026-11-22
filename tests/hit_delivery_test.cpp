#include <cstdlib>
#include <iostream>
#include "simulation/hit_delivery.h"
#include "support/combat_fixture.h"
using earthsiege2::binary_reader;
using earthsiege2::combatant;
using earthsiege2::deliver_blast;
using earthsiege2::deliver_shot;
using earthsiege2::hit_body;
using earthsiege2::hit_world;
using earthsiege2::model_transform;
using earthsiege2::projectile_ray;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::vec3;
namespace {
using event = std::pair<int, std::vector<int32_t>>;
struct world final : hit_world {
  std::optional<int32_t> ground;
  bool available{false};
  std::vector<int32_t> distances;
  std::vector<bool> kill;
  std::vector<event> events;
  auto terrain(projectile_ray const &r)->std::optional<int32_t> override {
    events.push_back({0, {r.length, r.slack}});
    return ground;
  }
  auto receive(hit_body &b, projectile_ray const &r, model_transform const &)->int32_t override {
    events.push_back({1, {b.id, r.length, r.armour, r.shield}});
    auto distance = distances.at(b.id);
    if(distance <= 0 || distance > r.length) {
      return 0;
    }
    events.push_back({2, {b.id, distance, r.armour, r.shield}});
    b.destroyed = b.destroyed || kill.at(b.id);
    return distance;
  }
  void engage(int id) override {
    events.push_back({3, {id}});
  }
  void friendly_warning(int id) override {
    events.push_back({4, {id}});
  }
  void taking_fire(int id, int owner, int16_t damage) override {
    events.push_back({5, {id, owner, damage}});
  }
  auto effect_available()->bool override {
    return available;
  }
  void effect(int16_t id, vec3<int32_t> const &p, int owner) override {
    events.push_back({6, {id, p[0], p[1], p[2], owner}});
  }
  void blocked(int owner, int obstacle) override {
    events.push_back({7, {owner, obstacle}});
  }
  void blast_damage(int id, int16_t damage, vec3<int32_t> const &p, int16_t radius, int owner) override {
    events.push_back({8, {id, damage, p[0], p[1], p[2], radius, owner}});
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
auto actors(binary_reader &f, world &w)->std::vector<hit_body> {
  std::vector<hit_body> bodies(f.integer<uint8_t>());
  for(auto &b : bodies) {
    static_cast<combatant &>(b) = earthsiege2::fixture::combat_unit(f);
    b.waiting = f.integer<uint8_t>();
    b.action = f.integer<uint8_t>();
    b.action_blocked = f.integer<uint8_t>();
    b.radius = f.integer<int32_t>();
    w.distances.push_back(f.integer<int32_t>());
    w.kill.push_back(f.integer<uint8_t>());
  }
  return bodies;
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original hit dispatch fixture"};
    }
    auto raw = read_file(argv[1]);
    binary_reader f{raw, "hit dispatch"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2HIT02") {
      f.fail("magic");
    }
    auto n = f.integer<uint32_t>();
    size_t sweeps{0};
    size_t blasts{0};
    size_t calls{0};
    for(size_t i{0}; i < n; ++i) {
      auto where = "case " + std::to_string(i);
      auto check{[&](int64_t a, int64_t b, std::string const &what){
        if(a != b) {
          f.fail(where + " " + what + ": got " + std::to_string(a) + " expected " + std::to_string(b));
        }
      }};
      auto kind = f.integer<uint8_t>();
      world w;
      auto bodies = actors(f, w);
      std::optional<random_state> rng;
      if(kind == 0) {
        auto ground = f.integer<int32_t>();
        if(ground >= 0) {
          w.ground = ground;
        }
        auto wingman = f.integer<int16_t>();
        w.available = f.integer<uint8_t>();
        projectile_ray ray;
        ray.frame = frame(f);
        ray.length = f.integer<int32_t>();
        ray.slack = f.integer<int16_t>();
        ray.armour = f.integer<int16_t>();
        ray.shield = f.integer<int16_t>();
        ray.owner = f.integer<int16_t>();
        auto excluded = f.integer<int16_t>();
        auto level = f.integer<int16_t>();
        rng = random(f);
        for(size_t j{0}; j < ray.effects.size(); ++j) {
          ray.effects[j] = int16_t(j);
        }
        auto r = deliver_shot(bodies, ray, excluded, level, wingman, *rng, w);
        check(r.distance, f.integer<int32_t>(), "distance");
        check(ray.length, f.integer<int32_t>(), "remaining length");
        check(ray.armour, f.integer<int16_t>(), "armour");
        check(ray.shield, f.integer<int16_t>(), "shield");
        check(r.engaged, f.integer<uint8_t>(), "engaged");
        auto inverse = frame(f);
        if(r.inverse.basis != inverse.basis || r.inverse.type != inverse.type ||
           r.inverse.flags != inverse.flags || r.inverse.translation != inverse.translation) {
          f.fail(where + " inverse");
        }
        ++sweeps;
      } else {
        vec3<int32_t> centre;
        for(auto &v : centre) {
          v = f.integer<int32_t>();
        }
        auto radius = f.integer<int32_t>();
        auto damage = f.integer<int16_t>();
        auto owner = f.integer<int16_t>();
        auto excluded = f.integer<int16_t>();
        auto hit = deliver_blast(bodies, centre, radius, damage, owner, excluded, w);
        check(hit, f.integer<uint8_t>(), "blast hit");
        ++blasts;
      }
      auto count = f.integer<uint16_t>();
      check(w.events.size(), count, "call count");
      calls += count;
      for(auto const &[id, values] : w.events) {
        check(id, f.integer<uint8_t>(), "call kind");
        check(values.size(), f.integer<uint8_t>(), "call size");
        for(auto v : values) {
          check(v, f.integer<int32_t>(), "call argument");
        }
      }
      if(rng) {
        earthsiege2::fixture::random_matches(f, *rng);
      }
    }
    f.require_end();
    std::cout << sweeps << " original shot sweeps, " << blasts << " blasts and " << calls
              << " ordered recipient calls match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

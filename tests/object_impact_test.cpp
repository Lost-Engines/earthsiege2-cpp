#include <cstdlib>
#include <iostream>
#include "simulation/object_impact.h"
#include "support/native_fixture.h"
using earthsiege2::binary_reader;
using earthsiege2::blast_object;
using earthsiege2::component_hit;
using earthsiege2::hit_object;
using earthsiege2::impact_kind;
using earthsiege2::object_impact_state;
using earthsiege2::object_impact_world;
using earthsiege2::projectile_ray;
using earthsiege2::read_file;
using earthsiege2::vec3;
namespace {
using event = std::pair<int, std::vector<int32_t>>;
struct world final : object_impact_world {
  object_impact_state *state{nullptr};
  bool kill{false};
  bool available{false};
  std::optional<int32_t> volume_hit;
  std::vector<vec3<int32_t>> points;
  std::optional<component_hit> selected;
  std::vector<event> events;
  auto component_position(size_t i)->vec3<int32_t> override {
    auto p = points.at(i);
    events.push_back({1, {int32_t(i), p[0], p[1], p[2]}});
    return p;
  }
  void damage(int16_t i, int16_t amount, int attacker) override {
    events.push_back({0, {i, amount, attacker != -1}});
    state->dead = state->dead || kill;
  }
  auto collision(projectile_ray const &)->std::optional<component_hit> override {
    events.push_back({2, {}});
    return selected;
  }
  auto volume(projectile_ray const &)->std::optional<int32_t> override {
    events.push_back({5, {}});
    return volume_hit;
  }
  auto effect_available()->bool override {
    return available;
  }
  void effect(int16_t id, vec3<int32_t> const &p, bool attached) override {
    events.push_back({3, {id, p[0], p[1], p[2], attached, 1}});
  }
  void debris(int group, vec3<int32_t> const &p) override {
    events.push_back({4, {group, p[0], p[1], p[2]}});
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original other-impact fixture"};
    }
    auto raw = read_file(argv[1]);
    binary_reader f{raw, "object impacts"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2OIM03") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    earthsiege2::fixture::native_capture t{f, {}};
    size_t calls{0};
    for(size_t i{0}; i < count; ++i) {
      t.where = "impact " + std::to_string(i);
      auto op = f.integer<uint8_t>();
      auto kind = impact_kind(f.integer<uint8_t>());
      object_impact_state s;
      world w;
      w.state = &s;
      s.position = t.vector<int32_t>();
      s.body_radius = f.integer<int32_t>();
      s.shape_radius = f.integer<int32_t>();
      s.hulk = f.integer<int16_t>();
      s.stages = f.integer<int16_t>();
      s.stash = f.integer<int16_t>();
      for(auto *p : {&s.dead, &s.invulnerable, &s.spheres, &s.spectator, &w.available, &w.kill}) {
        *p = f.integer<uint8_t>();
      }
      auto n = f.integer<uint8_t>();
      std::vector<int16_t> active;
      for(size_t j{0}; j < n; ++j) {
        w.points.push_back(t.vector<int32_t>());
        active.push_back(f.integer<int16_t>());
      }
      auto random = t.random();
      if(op == 0) {
        projectile_ray ray;
        for(auto &effect : ray.effects) {
          effect = f.integer<int16_t>();
        }
        ray.frame = t.frame();
        ray.length = f.integer<int32_t>();
        ray.slack = f.integer<int16_t>();
        ray.armour = f.integer<int16_t>();
        ray.shield = f.integer<int16_t>();
        auto distance = f.integer<int32_t>();
        auto component = f.integer<int16_t>();
        if(component >= 0) {
          w.selected = component_hit{distance, component};
        }
        auto volume = f.integer<int32_t>();
        if(volume >= 0) {
          w.volume_hit = volume;
        }
        ray.owner = f.integer<uint8_t>() ? 0 : -1;
        auto result = hit_object(s, kind, ray, random, w);
        t.check(result, f.integer<int32_t>(), "distance");
        t.check(ray.length, f.integer<int32_t>(), "ray length");
      } else {
        auto damage = f.integer<int16_t>();
        auto centre = t.vector<int32_t>();
        auto radius = f.integer<int16_t>();
        int owner = f.integer<uint8_t>() ? 0 : -1;
        blast_object(s, kind, active, damage, centre, radius, owner, random, w);
      }
      t.check(s.dead, f.integer<uint8_t>(), "dead");
      auto events = f.integer<uint16_t>();
      t.check(w.events.size(), events, "calls");
      calls += events;
      for(auto const &[id, values] : w.events) {
        t.check(id, f.integer<uint8_t>(), "call kind");
        t.check(values.size(), f.integer<uint8_t>(), "call size");
        for(auto v : values) {
          t.check(v, f.integer<int32_t>(), "argument");
        }
      }
      earthsiege2::fixture::random_matches(f, random);
    }
    f.require_end();
    std::cout << count << " original building/flyer impacts and " << calls << " ordered calls match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

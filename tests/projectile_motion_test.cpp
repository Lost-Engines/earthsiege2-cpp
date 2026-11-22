#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/projectile_motion.h"
#include "support/combat_fixture.h"
using earthsiege2::binary_reader;
using earthsiege2::bullet_state;
using earthsiege2::model_resource;
using earthsiege2::nearest_rocket_component;
using earthsiege2::projectile_ray;
using earthsiege2::projectile_target;
using earthsiege2::projectile_world;
using earthsiege2::random_state;
using earthsiege2::read_bullet_types;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::read_projectile_types;
using earthsiege2::read_rocket_types;
using earthsiege2::resource_store;
using earthsiege2::rocket_component;
using earthsiege2::rocket_context;
using earthsiege2::rocket_input;
using earthsiege2::rocket_state;
using earthsiege2::shape_part;
using earthsiege2::spawn_bullet;
using earthsiege2::spawn_rocket;
using earthsiege2::tick_bullet;
using earthsiege2::tick_rocket;
using earthsiege2::vec3;
namespace {
struct event {
  int kind{0};
  int id{0};
  vec3<int32_t> position{};
  projectile_ray ray;
  int32_t radius{0};
  int16_t damage{0};
  int owner{0};
  int excluded{-1};
};
struct world final : projectile_world {
  bool collision{false};
  std::vector<event> events;
  auto hit(projectile_ray const &r)->bool override {
    event e;
    e.kind = 1;
    e.ray = r;
    events.push_back(e);
    return collision;
  }
  void blast(vec3<int32_t> const &p, int32_t radius, int16_t damage, int owner, int excluded) override {
    event e;
    e.kind = 2;
    e.position = p;
    e.radius = radius;
    e.damage = damage;
    e.owner = owner;
    e.excluded = excluded;
    events.push_back(e);
  }
  void sound(int id, vec3<int32_t> const &p) override {
    event e;
    e.id = id;
    e.position = p;
    events.push_back(e);
  }
  void beep(int id) override {
    event e;
    e.kind = 3;
    e.id = id;
    events.push_back(e);
  }
};
struct capture {
  binary_reader &f;
  std::string where;
  size_t events{0};
  void check(int64_t a, int64_t b, std::string const &name) {
    if(a != b) {
      f.fail(where + " " + name + ": got " + std::to_string(a) + " expected " + std::to_string(b));
    }
  }
  template <typename T> auto vec()->vec3<T> {
    vec3<T> v;
    for(auto &x : v) {
      x = f.integer<T>();
    }
    return v;
  }
  auto random()->random_state {
    random_state::state s;
    for(auto &x : s.words) {
      x = f.integer<uint16_t>();
    }
    s.first = f.integer<uint8_t>();
    s.second = f.integer<uint8_t>();
    return random_state{s};
  }
  template <typename T> auto state()->T {
    T s;
    s.subtype = f.integer<int16_t>();
    s.projectile = f.integer<int16_t>();
    s.position = vec<int32_t>();
    s.angles = vec<int16_t>();
    s.speed = f.integer<int16_t>();
    s.age = f.integer<int16_t>();
    s.timer = f.integer<int16_t>();
    s.target = f.integer<int16_t>();
    s.cells.resize(f.integer<uint8_t>());
    for(auto &v : s.cells) {
      v = f.integer<int16_t>();
    }
    if constexpr(std::is_same_v<T, bullet_state>) {
      s.power = f.integer<int16_t>();
      s.factor = f.integer<int16_t>();
      s.rate = f.integer<int16_t>();
    } else {
      s.component = f.integer<int16_t>();
      s.beep = f.integer<int16_t>();
      s.tracked = f.integer<uint8_t>();
      s.strike = f.integer<uint8_t>();
      s.owner_eo = f.integer<uint8_t>();
      for(auto &v : s.latched) {
        v = f.integer<uint8_t>();
      }
    }
    return s;
  }
  template <typename T> void matches(T const &s) {
    auto e = state<T>();
    check(s.subtype, e.subtype, "subtype");
    check(s.projectile, e.projectile, "projectile");
    for(size_t i{0}; i < 3; ++i) {
      check(s.position[i], e.position[i], "position");
      check(s.angles[i], e.angles[i], "angle");
    }
    check(s.speed, e.speed, "speed");
    check(s.age, e.age, "age");
    check(s.timer, e.timer, "timer");
    check(s.target, e.target, "target");
    if(s.cells != e.cells) {
      f.fail(where + " cells");
    }
    if constexpr(std::is_same_v<T, bullet_state>) {
      check(s.power, e.power, "power");
      check(s.factor, e.factor, "factor");
      check(s.rate, e.rate, "rate");
    } else {
      check(s.component, e.component, "component");
      check(s.beep, e.beep, "beep");
      check(s.tracked, e.tracked, "tracked");
      check(s.strike, e.strike, "strike");
      check(s.owner_eo, e.owner_eo, "EO");
      if(s.latched != e.latched) {
        f.fail(where + " latches");
      }
    }
  }
  void emitted(std::span<event const> list) {
    auto n = f.integer<uint8_t>();
    check(list.size(), n, "events");
    events += n;
    for(auto const &e : list) {
      check(e.kind, f.integer<uint8_t>(), "event kind");
      if(e.kind == 0) {
        check(e.id, f.integer<int16_t>(), "sound");
        for(auto v : e.position) {
          check(v, f.integer<int32_t>(), "sound position");
        }
      } else if(e.kind == 1) {
        auto const &r{e.ray};
        for(auto v : r.frame.basis) {
          check(v, f.integer<int16_t>(), "ray basis");
        }
        check(r.frame.type, f.integer<uint8_t>(), "frame type");
        check(r.frame.flags, f.integer<uint8_t>(), "frame flags");
        for(auto v : r.frame.translation) {
          check(v, f.integer<int32_t>(), "ray origin");
        }
        check(r.length, f.integer<int32_t>(), "ray length");
        for(auto v : {r.slack, r.armour, r.shield, r.splash}) {
          check(v, f.integer<int16_t>(), "ray damage");
        }
        for(auto v : r.effects) {
          check(v, f.integer<int16_t>(), "effect");
        }
        check(r.owner, f.integer<int16_t>(), "ray owner");
        check(r.shot_type, f.integer<int16_t>(), "shot type");
      } else if(e.kind == 2) {
        for(auto v : e.position) {
          check(v, f.integer<int32_t>(), "blast origin");
        }
        check(e.radius, f.integer<int32_t>(), "radius");
        check(e.damage, f.integer<int16_t>(), "damage");
        check(e.owner, f.integer<int16_t>(), "blast owner");
        check(e.excluded, f.integer<int16_t>(), "excluded");
      } else {
        check(e.id, f.integer<int16_t>(), "beep");
      }
    }
  }
};
auto counts(model_resource const &model, int16_t shape)->std::span<int16_t const> {
  return std::get<shape_part>(model.roots.at(shape).content).cell_frame_counts;
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original projectile fixture"};
    }
    resource_store resources{argv[1]};
    auto projectiles = read_projectile_types(resources.read("dat/proj.dat"));
    auto bullets = read_bullet_types(resources.read("dat/bullets.dat"));
    auto rockets = read_rocket_types(resources.read("dat/rockets.dat"));
    auto bullet_model = read_model(resources.read("dts/bullets.dts"));
    auto rocket_model = read_model(resources.read("dts/rockets.dts"));
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "projectiles"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2PRJ01") {
      f.fail("magic");
    }
    auto n = f.integer<uint32_t>();
    capture test{f, {}, 0};
    std::array<size_t, 4> totals{};
    for(size_t i{0}; i < n; ++i) {
      auto kind = f.integer<uint8_t>();
      test.where = "record " + std::to_string(i) + " kind " + std::to_string(kind);
      ++totals.at(kind);
      world w;
      if(kind == 0) {
        auto subtype = f.integer<int16_t>();
        auto pos = test.vec<int32_t>();
        auto angles = test.vec<int16_t>();
        bool powered = f.integer<uint8_t>();
        auto power = f.integer<int16_t>();
        auto speed = f.integer<int16_t>();
        bool flyer = f.integer<uint8_t>();
        auto target = f.integer<int16_t>();
        f.integer<int16_t>();
        auto random = test.random();
        auto const &t{bullets.at(subtype)};
        auto s =
            spawn_bullet(subtype, pos, angles, powered ? std::optional<int16_t>{power} : std::nullopt, speed,
                         flyer, target, 0, t, projectiles, counts(bullet_model, t.shape), random, w);
        test.matches(s);
        test.emitted(w.events);
        earthsiege2::fixture::random_matches(f, random);
      } else if(kind == 1) {
        auto s = test.state<bullet_state>();
        auto delta = f.integer<int16_t>();
        w.collision = f.integer<uint8_t>();
        auto difficulty = f.integer<int16_t>();
        auto side = f.integer<int16_t>();
        projectile_target target{test.vec<int32_t>(), test.vec<int32_t>()};
        auto const &t{bullets.at(s.subtype)};
        auto done = tick_bullet(s, t, projectiles.at(s.projectile), counts(bullet_model, t.shape), delta,
                                difficulty, side, target, w);
        test.check(done, f.integer<uint8_t>(), "done");
        test.matches(s);
        test.emitted(w.events);
      } else if(kind == 2) {
        auto subtype = f.integer<int16_t>();
        auto pos = test.vec<int32_t>();
        auto angles = test.vec<int16_t>();
        auto speed = f.integer<int16_t>();
        bool player = f.integer<uint8_t>();
        bool lock = f.integer<uint8_t>();
        auto target = f.integer<int16_t>();
        auto owner_kind = f.integer<int16_t>();
        std::array<int16_t, 3> recycled;
        for(auto &v : recycled) {
          v = f.integer<int16_t>();
        }
        std::vector<rocket_component> components(f.integer<uint8_t>());
        for(auto &c : components) {
          c.alive = f.integer<uint8_t>();
          c.position = test.vec<int32_t>();
        }
        auto component = nearest_rocket_component(pos, angles, components);
        auto const &t{rockets.at(subtype)};
        auto s = spawn_rocket(subtype, pos, angles, speed, player, lock, target, owner_kind, 0, t,
                              projectiles, counts(rocket_model, t.shape), component, recycled, w);
        test.matches(s);
        test.emitted(w.events);
      } else {
        auto s = test.state<rocket_state>();
        auto delta = f.integer<int16_t>();
        w.collision = f.integer<uint8_t>();
        rocket_context c;
        c.player = f.integer<uint8_t>();
        c.selected = f.integer<int16_t>();
        c.emitting = f.integer<uint8_t>();
        c.jamming = f.integer<uint8_t>();
        c.spoof = f.integer<uint8_t>();
        rocket_input input;
        input.held = f.integer<uint8_t>();
        for(auto &v : input.axes) {
          v = f.integer<int16_t>();
        }
        c.camera = test.vec<int32_t>();
        c.aim = test.vec<int32_t>();
        auto const &t{rockets.at(s.subtype)};
        auto done = tick_rocket(s, t, projectiles.at(s.projectile), counts(rocket_model, t.shape), delta, c,
                                input, w);
        test.check(done, f.integer<uint8_t>(), "done");
        test.matches(s);
        test.emitted(w.events);
        test.check(input.held, f.integer<uint8_t>(), "held");
        test.check(input.driving, f.integer<uint8_t>(), "driving");
        for(auto v : input.axes) {
          test.check(v, f.integer<int16_t>(), "axis");
        }
      }
    }
    f.require_end();
    std::cout << totals[0] << " bullet spawns, " << totals[1] << " bullet ticks, " << totals[2]
              << " missile spawns and " << totals[3] << " missile ticks match (" << test.events
              << " ordered events)\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/beams.h"
#include "support/native_fixture.h"
using earthsiege2::beam_tracer;
using earthsiege2::beam_world;
using earthsiege2::binary_reader;
using earthsiege2::find_projectile;
using earthsiege2::fire_beam;
using earthsiege2::projectile_ray;
using earthsiege2::read_beam_types;
using earthsiege2::read_file;
using earthsiege2::read_projectile_types;
using earthsiege2::resource_store;
using earthsiege2::tick_beam;
using earthsiege2::vec3;
namespace {
struct world final : beam_world {
  int32_t distance{0};
  projectile_ray ray;
  int sound_id{0};
  vec3<int32_t> sound_position{};
  std::vector<int> calls;
  auto hit(projectile_ray const &r)->int32_t override {
    ray = r;
    calls.push_back(1);
    return distance;
  }
  void sound(int id, vec3<int32_t> const &p) override {
    sound_id = id;
    sound_position = p;
    calls.push_back(0);
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original beam fixture"};
    }
    resource_store resources{argv[1]};
    auto types = read_beam_types(resources.read("dat/beam.dat"));
    auto projectiles = read_projectile_types(resources.read("dat/proj.dat"));
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "beams"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2BEM01") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    earthsiege2::fixture::native_capture t{f, {}};
    size_t fires{0};
    size_t ticks{0};
    size_t tracers{0};
    size_t points{0};
    for(size_t i{0}; i < count; ++i) {
      t.where = "beam operation " + std::to_string(i);
      auto kind = f.integer<uint8_t>();
      if(kind == 1) {
        beam_tracer s;
        s.timer = f.integer<int16_t>();
        auto delta = f.integer<int16_t>();
        auto done = tick_beam(s, delta);
        t.check(s.timer, f.integer<int16_t>(), "timer");
        t.check(done, f.integer<uint8_t>(), "expired");
        ++ticks;
        continue;
      }
      auto subtype = f.integer<int16_t>();
      auto frame = t.frame();
      auto range = f.integer<int32_t>();
      auto power = f.integer<int16_t>();
      world w;
      w.distance = f.integer<int32_t>();
      auto random = t.random();
      auto result = fire_beam(subtype, frame, range, power, 0, types.at(subtype),
                              projectiles.at(find_projectile(projectiles, 4, subtype)), random, w);
      t.matches(frame);
      auto calls = f.integer<uint8_t>();
      t.check(w.calls.size(), calls, "calls");
      for(auto call : w.calls) {
        t.check(call, f.integer<uint8_t>(), "call kind");
        if(call == 1) {
          auto const &r{w.ray};
          t.matches(r.frame);
          t.check(r.length, f.integer<int32_t>(), "length");
          for(auto v : {r.slack, r.armour, r.shield, r.splash}) {
            t.check(v, f.integer<int16_t>(), "damage");
          }
          for(auto v : r.effects) {
            t.check(v, f.integer<int16_t>(), "effect");
          }
          t.check(r.owner, f.integer<int16_t>(), "owner");
          t.check(r.shot_type, f.integer<int16_t>(), "shot type");
        } else {
          t.check(w.sound_id, f.integer<int16_t>(), "sound");
          if(w.sound_position != t.vector<int32_t>()) {
            f.fail(t.where + " sound position");
          }
        }
      }
      auto n = f.integer<uint16_t>();
      t.check(result.size(), n, "tracer count");
      tracers += n;
      for(auto const &s : result) {
        t.check(s.subtype, f.integer<int16_t>(), "subtype");
        if(s.position != t.vector<int32_t>()) {
          f.fail(t.where + " tracer position");
        }
        t.check(s.quads, f.integer<int16_t>(), "quads");
        t.check(s.jagged, f.integer<uint8_t>(), "jagged");
        t.check(s.timer, f.integer<int16_t>(), "timer");
        t.check(s.owner, f.integer<int16_t>(), "owner");
        auto vertices = f.integer<uint16_t>();
        t.check(s.points.size(), vertices, "point count");
        points += vertices;
        for(auto const &p : s.points) {
          if(p != t.vector<int32_t>()) {
            f.fail(t.where + " tracer vertex");
          }
        }
      }
      earthsiege2::fixture::random_matches(f, random);
      ++fires;
    }
    f.require_end();
    std::cout << fires << " original beams, " << tracers << " tracers, " << points << " vertices and "
              << ticks << " lifetime ticks match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

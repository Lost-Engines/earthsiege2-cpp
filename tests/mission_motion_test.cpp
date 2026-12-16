#include <cstdlib>
#include <iostream>
#include "render/scene_renderer.h"
#include "simulation/mission_motion.h"
#include "support/native_fixture.h"
using earthsiege2::binary_reader;
using earthsiege2::mission_motion;
using earthsiege2::motion_effects;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_mission_script;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::vec3;
namespace {
// Damage recipients and sound playback are boundaries of this trajectory fixture.
struct effects : motion_effects {
  size_t damage_calls{0};
  size_t footfalls{0};
  void bump(size_t) override {}
  void blast(size_t, int16_t, vec3<int32_t> const &, int16_t, int) override {
    ++damage_calls;
  }
  void damage(size_t, int16_t, int16_t) override {
    ++damage_calls;
  }
  void spread_damage(size_t, int16_t, int16_t) override {}
  void local_sound(size_t, int) override {}
  void sound(size_t, int id, vec3<int32_t> const &) override {
    if(id == 29) {
      ++footfalls;
    }
  }
  void shake(size_t, int) override {}
  void step_kick(size_t) override {}
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original scene-motion fixture"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "mission motion"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2MMO01") {
      f.fail("magic");
    }
    auto blob{[&]{return f.take(f.integer<uint32_t>());}};
    auto script = read_mission_script(blob());
    auto squad = read_squad(blob());
    scene_loader loader{resources};
    auto original = loader.load(script, squad.members);
    auto count = f.integer<uint32_t>();
    effects e;
    {
      scene_renderer renderer{resources, original};
      auto rigs = renderer.rigs(original);
      mission_motion motion{resources, original, rigs, e};
      for(size_t i{0}; i < count; ++i) {
        vec3<int32_t> p;
        for(auto &v : p) {
          v = f.integer<int32_t>();
        }
        if(motion.blocked_by_structure(p) != bool(f.integer<uint8_t>())) {
          f.fail("building footprint " + std::to_string(i));
        }
      }
    }
    auto cases = f.integer<uint16_t>();
    size_t ticks{0};
    size_t nodes{0};
    for(size_t ci{0}; ci < cases; ++ci) {
      auto scene = loader.load(script, squad.members);
      scene.random = random_state{};
      for(auto &v : scene.actors[0].position) {
        v = f.integer<int32_t>();
      }
      scene.actors[0].heading = f.integer<int16_t>();
      auto frames = f.integer<uint16_t>();
      scene_renderer renderer{resources, scene};
      auto rigs = renderer.rigs(scene);
      mission_motion motion{resources, scene, rigs, e};
      if(motion.player() != 0) {
        f.fail("player identity");
      }
      for(size_t tick{0}; tick < frames; ++tick) {
        auto turn = f.integer<int16_t>();
        auto axis = f.integer<int16_t>();
        motion.move(0, 81);
        motion.pilot(0, turn, axis, 81, {});
        auto const &s{motion.walker(0)->state()};
        earthsiege2::fixture::native_capture check{f, "case " + std::to_string(ci) + " tick " + std::to_string(tick)};
        for(auto v : s.position) {
          check.check(v, f.integer<int32_t>(), "position");
        }
        for(auto v : s.angles) {
          check.check(v, f.integer<int16_t>(), "angle");
        }
        for(auto v : {s.speed, s.throttle, s.rate}) {
          check.check(v, f.integer<int16_t>(), "control");
        }
        check.check(s.sliding, bool(f.integer<uint8_t>()), "slide");
        for(auto v : s.slide_velocity) {
          check.check(v, f.integer<int32_t>(), "slide velocity");
        }
        auto transforms = f.integer<uint16_t>();
        check.check(rigs[0].pose->transforms().size(), size_t(transforms), "joint count");
        for(auto const &node : rigs[0].pose->transforms()) {
          check.matches(node);
        }
        earthsiege2::fixture::random_matches(f, scene.random);
        if(scene.actors[0].position != s.position || scene.actors[0].heading != s.angles[2]) {
          f.fail("scene placement stale");
        }
        ++ticks;
        nodes += transforms;
      }
    }
    f.require_end();
    std::cout << count << " original building footprint probes and " << ticks << " mission movement steps ("
              << nodes << " joint poses) match; " << e.damage_calls << " contact damage calls, "
              << e.footfalls << " footfalls\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

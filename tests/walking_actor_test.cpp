#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/fixed_math.h"
#include "simulation/walking_actor.h"
#include "support/native_fixture.h"
using earthsiege2::animation_state;
using earthsiege2::binary_reader;
using earthsiege2::gait_context;
using earthsiege2::gait_effects;
using earthsiege2::model_instance;
using earthsiege2::model_transform;
using earthsiege2::random_state;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::resource_store;
using earthsiege2::shape_part;
using earthsiege2::vec3;
using earthsiege2::walking_actor;
using earthsiege2::walking_contacts;
using earthsiege2::walking_state;
using earthsiege2::wrap_word;
namespace {
auto fields(animation_state const &s)->std::array<int16_t, 23> {
  return {s.sequence,
          s.frame,
          s.next_sequence,
          s.next_frame,
          s.armed_frame,
          s.destination,
          s.destination_frame,
          s.transition_duration,
          s.transition_key,
          s.request,
          s.request_frame,
          s.request_flags,
          s.offset,
          s.duration,
          int16_t(s.ground),
          s.movement.translation[0],
          s.movement.translation[1],
          s.movement.translation[2],
          wrap_word(s.movement.rotation[0]),
          wrap_word(s.movement.rotation[1]),
          wrap_word(s.movement.rotation[2]),
          s.rate,
          s.flags};
}
struct event {
  uint8_t kind{0};
  vec3<int32_t> position{};
  bool blocked{false};
  int16_t sound{0};
  bool operator==(event const &) const = default;
};
struct contacts : walking_contacts {
  int32_t ground{0};
  std::array<bool, 2> blocks{};
  size_t count{0};
  std::vector<event> events;
  auto height(vec3<int32_t> const &p)->int32_t override {
    events.push_back({0, p});
    return ground;
  }
  auto blocked(walking_state &s, model_instance const &)->bool override {
    bool value = blocks.at(count++);
    events.push_back({1, s.position, value});
    return value;
  }
  void local_sound(int id) override {
    events.push_back({2, {}, false, int16_t(id)});
  }
  void feet(walking_state &, model_instance &) override {
    events.push_back({3});
  }
};
void check_transform(binary_reader &f, model_transform const &actual, std::string const &label) {
  model_transform expected;
  for(auto &x : expected.basis) {
    x = f.integer<int16_t>();
  }
  expected.type = f.integer<uint8_t>();
  expected.flags = f.integer<uint8_t>();
  for(auto &x : expected.translation) {
    x = f.integer<int32_t>();
  }
  if(expected.basis != actual.basis || expected.type != actual.type ||
     expected.translation != actual.translation) {
    f.fail(label + " transform");
  }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and joined walking fixture"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "walking actor"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2JWK01") {
      f.fail("magic");
    }
    earthsiege2::fixture::native_capture t{f, {}};
    auto profiles = f.integer<uint16_t>();
    size_t steps{0};
    size_t nodes{0};
    struct effects final : gait_effects {
      void avoid(int16_t &, int16_t &, bool, gait_context const &) override {}
      void spread_damage(int16_t, int16_t) override {}
      void sound(int) override {}
    } fx;
    for(size_t p{0}; p < profiles; ++p) {
      auto name = f.take(f.integer<uint8_t>());
      std::string key{reinterpret_cast<char const *>(name.data()), name.size()};
      auto type = read_chassis_profile(resources.read(key));
      auto geometry = read_model(resources.read("dts/" + key.substr(4, key.size() - 8) + ".dts"));
      auto const &shape{std::get<shape_part>(geometry.roots.at(0).content)};
      model_instance pose{shape};
      auto pos = t.vector<int32_t>();
      auto angles = t.vector<int16_t>();
      walking_actor actor{type, *shape.animation, pos, angles, true};
      random_state random;
      auto count = f.integer<uint16_t>();
      for(size_t i{0}; i < count; ++i) {
        t.where = key + " step " + std::to_string(i);
        auto delta = f.integer<int16_t>();
        auto turn = f.integer<int16_t>();
        auto axis = f.integer<int16_t>();
        contacts world;
        world.ground = f.integer<int32_t>();
        for(auto &v : world.blocks) {
          v = f.integer<uint8_t>();
        }
        actor.move(pose, delta, random, world);
        gait_context context;
        context.normal = vec3<int16_t>{0, 0, 2048};
        actor.pilot(turn, axis, delta, context, fx);
        auto const &s{actor.state()};
        for(auto v : s.position) {
          t.check(v, f.integer<int32_t>(), "position");
        }
        for(auto v : s.angles) {
          t.check(v, f.integer<int16_t>(), "angles");
        }
        for(auto v : s.body.basis) {
          t.check(v, f.integer<int16_t>(), "body");
        }
        t.check(s.body.type, f.integer<uint8_t>(), "body type");
        t.check(s.cached, f.integer<uint8_t>(), "cached");
        for(auto v : {s.speed, s.throttle, s.rate, actor.controller().state().turn_rate}) {
          t.check(v, f.integer<int16_t>(), "controller");
        }
        t.check(s.unstick, f.integer<int32_t>(), "unstick");
        t.check(s.bias, f.integer<int16_t>(), "bias");
        t.check(s.backing, f.integer<uint8_t>(), "backing");
        t.check(s.throttle_dirty, f.integer<uint8_t>(), "throttle dirty");
        for(auto v : s.saved_position) {
          t.check(v, f.integer<int32_t>(), "saved position");
        }
        auto const &thread{actor.controller().playback()};
        for(auto v : fields(thread.state())) {
          t.check(v, f.integer<int16_t>(), "animation state");
        }
        check_transform(f, thread.state().root, t.where + " root");
        check_transform(f, thread.world(), t.where + " animation world");
        t.check(thread.elapsed(), f.integer<int32_t>(), "elapsed");
        auto n = f.integer<uint16_t>();
        t.check(pose.transforms().size(), n, "nodes");
        for(auto const &node : pose.transforms()) {
          check_transform(f, node, t.where + " joint");
        }
        nodes += n;
        auto calls = f.integer<uint8_t>();
        t.check(world.events.size(), calls, "calls");
        for(auto const &e : world.events) {
          t.check(e.kind, f.integer<uint8_t>(), "call kind");
          if(e.kind <= 1) {
            for(auto v : e.position) {
              t.check(v, f.integer<int32_t>(), "call position");
            }
          }
          if(e.kind == 1) {
            t.check(e.blocked, f.integer<uint8_t>(), "blocked");
          }
          if(e.kind == 2) {
            t.check(e.sound, f.integer<int16_t>(), "sound");
          }
        }
        earthsiege2::fixture::random_matches(f, random);
        ++steps;
      }
    }
    f.require_end();
    std::cout << steps << " joined original movement/control steps and " << nodes << " joint poses match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

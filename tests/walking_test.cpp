#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/fixed_math.h"
#include "simulation/walking.h"
using earthsiege2::animation_state;
using earthsiege2::animation_thread;
using earthsiege2::binary_reader;
using earthsiege2::model_instance;
using earthsiege2::model_transform;
using earthsiege2::normalise_chassis;
using earthsiege2::random_state;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::resource_store;
using earthsiege2::shape_part;
using earthsiege2::vec3;
using earthsiege2::walk_step;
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
      throw std::runtime_error{"expected resources and native walking fixture"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "walking"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2WLK01") {
      f.fail("magic");
    }
    auto profiles = f.integer<uint32_t>();
    size_t steps{0};
    size_t nodes{0};
    for(uint32_t p{0}; p < profiles; ++p) {
      binary_reader keyfile{f.take(f.integer<uint32_t>())};
      auto key = keyfile.cstring();
      auto type = normalise_chassis(read_chassis_profile(resources.read(key)));
      auto geometry = read_model(resources.read("dts/" + key.substr(4, key.size() - 8) + ".dts"));
      auto const &shape{std::get<shape_part>(geometry.roots.at(0).content)};
      auto const &animation{*shape.animation};
      auto count = f.integer<uint32_t>();
      for(uint32_t c{0}; c < count; ++c) {
        auto label = key + " case " + std::to_string(c);
        animation_thread thread{animation};
        thread.set(type.field(16));
        model_instance pose{shape};
        auto ops = f.integer<uint8_t>();
        for(uint8_t i{0}; i < ops; ++i) {
          auto kind = f.integer<uint8_t>();
          auto a = f.integer<int16_t>();
          if(kind == 2) {
            thread.step(a);
          } else {
            auto b = f.integer<int16_t>();
            auto d = f.integer<int16_t>();
            if(kind == 0) {
              thread.set(a, b, d);
            } else if(kind == 1) {
              thread.target(a, b, d);
            } else {
              f.fail("operation");
            }
          }
        }
        auto seed = f.integer<int16_t>();
        auto delta = f.integer<int16_t>();
        random_state random{seed};
        walking_state s;
        contacts world;
        for(auto &x : s.position) {
          x = f.integer<int32_t>();
        }
        for(auto &x : s.angles) {
          x = f.integer<int16_t>();
        }
        s.speed = f.integer<int16_t>();
        s.rate = f.integer<int16_t>();
        s.throttle = f.integer<int16_t>();
        s.player = f.integer<uint8_t>();
        s.sliding = f.integer<uint8_t>();
        for(auto &x : s.slide_velocity) {
          x = f.integer<int32_t>();
        }
        world.ground = f.integer<int32_t>();
        for(auto &x : world.blocks) {
          x = f.integer<uint8_t>();
        }
        s.unstick = f.integer<int32_t>();
        s.bias = f.integer<int16_t>();
        s.backing = f.integer<uint8_t>();
        walk_step(s, thread, pose, type, delta, random, world);
        auto check{[&]<typename T>(T value, std::string const &name){
          auto expected = f.integer<T>();
          if(expected != value) {
            f.fail(label + " " + name + ": " + std::to_string(value) + " != " + std::to_string(expected));
          }
        }};
        for(auto x : s.position) {
          check(x, "position");
        }
        for(auto x : s.angles) {
          check(x, "angles");
        }
        for(auto x : s.body.basis) {
          check(x, "body");
        }
        check(s.body.type, "body type");
        check(uint8_t(s.cached), "cached");
        check(s.speed, "speed");
        check(s.throttle, "throttle");
        check(s.rate, "rate");
        check(s.unstick, "unstick");
        check(s.bias, "bias");
        check(uint8_t(s.backing), "backing");
        check(uint8_t(s.throttle_dirty), "throttle dirty");
        for(auto x : s.saved_position) {
          check(x, "saved position");
        }
        auto ts = fields(thread.state());
        for(size_t i{0}; i < ts.size(); ++i) {
          check(ts[i], "thread " + std::to_string(i));
        }
        check_transform(f, thread.state().root, label + " root");
        check_transform(f, thread.world(), label + " world");
        check(int32_t(thread.elapsed()), "elapsed");
        auto node_count = f.integer<uint16_t>();
        if(node_count != pose.transforms().size()) {
          f.fail(label + " nodes");
        }
        for(size_t i{0}; i < node_count; ++i) {
          check_transform(f, pose.transforms()[i], label + " node " + std::to_string(i));
        }
        nodes += node_count;
        auto events = f.integer<uint8_t>();
        if(events != world.events.size()) {
          f.fail(label + " events");
        }
        for(size_t i{0}; i < events; ++i) {
          event e;
          e.kind = f.integer<uint8_t>();
          if(e.kind <= 1) {
            for(auto &x : e.position) {
              x = f.integer<int32_t>();
            }
          }
          if(e.kind == 1) {
            e.blocked = f.integer<uint8_t>();
          }
          if(e.kind == 2) {
            e.sound = f.integer<int16_t>();
          }
          if(e != world.events[i]) {
            f.fail(label + " event " + std::to_string(i));
          }
        }
        for(auto x : random.snapshot().words) {
          check(x, "random word");
        }
        check(uint8_t(random.snapshot().first), "random first");
        check(uint8_t(random.snapshot().second), "random second");
        ++steps;
      }
    }
    f.require_end();
    std::cout << steps << " original walking/recovery steps and " << nodes << " joint poses match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

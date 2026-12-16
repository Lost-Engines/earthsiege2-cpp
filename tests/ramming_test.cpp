#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/fixed_math.h"
#include "simulation/walking.h"
#include "support/native_fixture.h"
using earthsiege2::animation_state;
using earthsiege2::animation_thread;
using earthsiege2::binary_reader;
using earthsiege2::model_instance;
using earthsiege2::model_transform;
using earthsiege2::normalise_chassis;
using earthsiege2::ram_step;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::resource_store;
using earthsiege2::shape_part;
using earthsiege2::vec3;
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
    events.push_back({2, s.position, value});
    return value;
  }
  void local_sound(int id) override {
    events.push_back({2, {}, false, int16_t(id)});
  }
  void feet(walking_state &, model_instance &) override {
    events.push_back({1});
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
      throw std::runtime_error{"expected resources and original ramming fixture"};
    }
    resource_store resources{argv[1]};
    auto bytes = read_file(argv[2]);
    binary_reader f{bytes};
    f.take(8);
    auto count = f.integer<uint32_t>();
    for(unsigned i{0}; i < count; ++i) {
      auto name = f.take(f.integer<uint8_t>());
      std::string key{reinterpret_cast<char const *>(name.data()), name.size()};
      earthsiege2::fixture::native_capture check{f, key + " " + std::to_string(i)};
      auto profile = normalise_chassis(read_chassis_profile(resources.read(key)));
      auto model = read_model(resources.read("dts/" + key.substr(4, key.size() - 8) + ".dts"));
      auto const &shape{std::get<shape_part>(model.roots[0].content)};
      model_instance pose{shape};
      animation_thread thread{*shape.animation};
      thread.set(profile.field(16));
      auto seq = f.integer<int16_t>();
      auto frame = f.integer<int16_t>();
      auto fraction = f.integer<int16_t>();
      thread.set(seq, frame, fraction);
      walking_state s;
      s.position = check.vector<int32_t>();
      s.angles = check.vector<int16_t>();
      s.speed = f.integer<int16_t>();
      s.rate = f.integer<int16_t>();
      auto delta = f.integer<int16_t>();
      contacts world;
      world.ground = f.integer<int32_t>();
      world.blocks[0] = f.integer<uint8_t>();
      check.check(ram_step(s, thread, pose, profile, delta, world), world.blocks[0], "blocked");
      for(auto v : s.position) {
        check.check(v, f.integer<int32_t>(), "position");
      }
      for(auto v : s.angles) {
        check.check(v, f.integer<int16_t>(), "angles");
      }
      check.check(s.cached, f.integer<uint8_t>(), "cached");
      for(auto v : fields(thread.state())) {
        check.check(v, f.integer<int16_t>(), "animation state");
      }
      check_transform(f, thread.state().root, check.where + " root");
      check_transform(f, thread.world(), check.where + " thread world");
      check.check(thread.elapsed(), f.integer<int32_t>(), "elapsed");
      auto nodes = f.integer<uint16_t>();
      check.check(pose.transforms().size(), nodes, "nodes");
      for(auto const &t : pose.transforms()) {
        check_transform(f, t, check.where + " joint");
      }
      auto calls = f.integer<uint8_t>();
      check.check(world.events.size(), calls, "calls");
      for(auto const &e : world.events) {
        check.check(e.kind, f.integer<uint8_t>(), "call kind");
        if(e.kind != 1) {
          for(auto v : e.position) {
            check.check(v, f.integer<int32_t>(), "call position");
          }
        }
      }
    }
    f.require_end();
    std::cout << count << " original ramming movements, poses and contacts match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

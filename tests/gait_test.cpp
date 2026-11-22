#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/fixed_math.h"
#include "simulation/locomotion.h"
using earthsiege2::animation_state;
using earthsiege2::binary_reader;
using earthsiege2::model_transform;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::resource_store;
using earthsiege2::shape_part;
using earthsiege2::walking_controller;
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
void transform(binary_reader &f, model_transform const &t, std::string const &label) {
  model_transform expected;
  for(auto &v : expected.basis) {
    v = f.integer<int16_t>();
  }
  expected.type = f.integer<uint8_t>();
  expected.flags = f.integer<uint8_t>();
  for(auto &v : expected.translation) {
    v = f.integer<int32_t>();
  }
  if(expected.basis != t.basis || expected.type != t.type || expected.translation != t.translation) {
    f.fail(label + " transform");
  }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and native gait fixture"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "gaits"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2GAI01") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    size_t steps{0};
    for(uint32_t i{0}; i < count; ++i) {
      binary_reader keyfile{f.take(f.integer<uint32_t>())};
      auto key = keyfile.cstring();
      auto profile = read_chassis_profile(resources.read(key));
      auto geometry = read_model(resources.read("dts/" + key.substr(4, key.size() - 8) + ".dts"));
      auto const &animation{*std::get<shape_part>(geometry.roots.at(0).content).animation};
      walking_controller control{profile, animation};
      auto ticks = f.integer<uint32_t>();
      for(uint32_t tick{0}; tick < ticks; ++tick) {
        auto turn = f.integer<int16_t>();
        auto speed = f.integer<int16_t>();
        control.control(turn, speed, 81);
        control.advance_animation(81);
        auto const &s{control.state()};
        std::array<int16_t, 4> actual{s.speed, s.heading, s.turn_rate, s.animation_rate};
        auto label = key + " tick " + std::to_string(tick);
        for(size_t j{0}; j < actual.size(); ++j) {
          auto expected = f.integer<int16_t>();
          if(expected != actual[j]) {
            f.fail(label + " control " + std::to_string(j) + ": " + std::to_string(actual[j]) +
                   " != " + std::to_string(expected));
          }
        }
        auto state = fields(control.playback().state());
        for(size_t j{0}; j < state.size(); ++j) {
          auto expected = f.integer<int16_t>();
          if(expected != state[j]) {
            f.fail(label + " thread " + std::to_string(j) + ": " + std::to_string(state[j]) +
                   " != " + std::to_string(expected));
          }
        }
        transform(f, control.playback().state().root, label + " root");
        transform(f, control.playback().world(), label + " world");
        if(f.integer<int32_t>() != control.playback().elapsed()) {
          f.fail(label + " elapsed");
        }
        ++steps;
      }
    }
    f.require_end();
    std::cout << steps << " original gait snapshots across " << count << " walking chassis match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

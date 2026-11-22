#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/fixed_math.h"
#include "simulation/locomotion.h"
#include "simulation/model_math.h"
using earthsiege2::animation_state;
using earthsiege2::binary_reader;
using earthsiege2::gait_context;
using earthsiege2::gait_effects;
using earthsiege2::model_transform;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::resource_store;
using earthsiege2::rotation_transform;
using earthsiege2::shape_part;
using earthsiege2::vec2;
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
namespace {
struct effects : gait_effects {
  vec2<int16_t> output{};
  std::vector<std::vector<int16_t>> events;
  void avoid(int16_t &turn, int16_t &speed, bool ignore, gait_context const &) override {
    events.push_back({0, turn, speed, int16_t(ignore)});
    turn = output[0];
    speed = output[1];
  }
  void spread_damage(int16_t maximum, int16_t odds) override {
    events.push_back({1, maximum, odds});
  }
  void sound(int id) override {
    events.push_back({2, int16_t(id)});
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original gait conditions"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "gait conditions"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2GAC01") {
      f.fail("magic");
    }
    auto profiles = f.integer<uint32_t>();
    size_t steps{0};
    size_t events{0};
    for(uint32_t p{0}; p < profiles; ++p) {
      binary_reader namefile{f.take(f.integer<uint32_t>())};
      auto key = namefile.cstring();
      auto type = read_chassis_profile(resources.read(key));
      auto model = read_model(resources.read("dts/" + key.substr(4, key.size() - 8) + ".dts"));
      auto const &animation{*std::get<shape_part>(model.roots[0].content).animation};
      auto cases = f.integer<uint16_t>();
      for(uint16_t c{0}; c < cases; ++c) {
        walking_controller control{type, animation};
        auto seq = f.integer<int16_t>();
        auto frame = f.integer<int16_t>();
        auto offset = f.integer<int16_t>();
        control.playback().set(seq, frame, offset);
        auto &state{control.state()};
        state.speed = f.integer<int16_t>();
        state.heading = f.integer<int16_t>();
        state.turn_rate = f.integer<int16_t>();
        state.animation_rate = f.integer<int16_t>();
        auto pitch = f.integer<int16_t>();
        auto roll = f.integer<int16_t>();
        gait_context context;
        effects e;
        context.backoff = f.integer<int32_t>();
        for(auto field : {&context.player, &context.immobile, &context.legs_damaged, &context.legs_crippled,
                          &context.reactor_degraded, &context.reactor_critical, &context.backing,
                          &context.collapsed, &context.turbo_engaged}) {
          *field = f.integer<uint8_t>();
        }
        context.turbo_damage = f.integer<int16_t>();
        if(f.integer<uint8_t>()) {
          context.normal.emplace();
          for(auto &x : *context.normal) {
            x = f.integer<int16_t>();
          }
        }
        for(auto &x : e.output) {
          x = f.integer<int16_t>();
        }
        auto n = f.integer<uint16_t>();
        for(uint16_t j{0}; j < n; ++j) {
          auto turn = f.integer<int16_t>();
          auto desired = f.integer<int16_t>();
          auto delta = f.integer<int16_t>();
          bool ignore = f.integer<uint8_t>();
          context.body = rotation_transform({pitch, roll, state.heading});
          e.events.clear();
          control.control(turn, desired, delta, context, e, ignore);
          control.advance_animation(delta);
          auto label = key + " case " + std::to_string(c) + " tick " + std::to_string(j);
          auto check{[&]<typename T>(T value, std::string const &field){
            auto expected = f.integer<T>();
            if(value != expected) {
              f.fail(label + " " + field + ": " + std::to_string(value) + " != " + std::to_string(expected));
            }
          }};
          check(state.speed, "speed");
          check(state.heading, "heading");
          check(state.turn_rate, "turn rate");
          check(state.animation_rate, "animation rate");
          check(context.backoff, "backoff");
          check(uint8_t(context.backing), "backing");
          check(uint8_t(context.collapsed), "collapsed");
          auto ts = fields(control.playback().state());
          for(size_t k{0}; k < ts.size(); ++k) {
            check(ts[k], "thread " + std::to_string(k));
          }
          transform(f, control.playback().state().root, label + " root");
          transform(f, control.playback().world(), label + " world");
          check(int32_t(control.playback().elapsed()), "elapsed");
          check(uint8_t(e.events.size()), "event count");
          for(auto const &actual : e.events) {
            auto kind = f.integer<uint8_t>();
            std::vector<int16_t> expected{kind};
            for(int k{0}; k < (kind == 0 ? 3 : kind == 1 ? 2 : 1); ++k) {
              expected.push_back(f.integer<int16_t>());
            }
            if(expected != actual) {
              f.fail(label + " event");
            }
            ++events;
          }
          ++steps;
        }
      }
    }
    f.require_end();
    std::cout << steps << " original gait-condition snapshots and " << events << " ordered effects match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

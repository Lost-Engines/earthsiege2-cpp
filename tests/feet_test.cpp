#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/footsteps.h"
using earthsiege2::animation_state;
using earthsiege2::binary_reader;
using earthsiege2::footstep_effects;
using earthsiege2::footstep_state;
using earthsiege2::model_transform;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::resource_store;
using earthsiege2::update_footsteps;
using earthsiege2::vec3;
namespace {
struct effects : footstep_effects {
  std::vector<std::vector<int64_t>> events;
  void sound(int id, vec3<int32_t> const &p) override {
    events.push_back({0, id, p[0], p[1], p[2]});
  }
  void kick() override {
    events.push_back({1});
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original footstep fixture"};
    }
    resource_store resources{argv[1]};
    auto data = read_file(argv[2]);
    binary_reader f{data, "feet"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2FET01") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    size_t cases{0};
    size_t shadows{0};
    size_t sounds{0};
    size_t kicks{0};
    for(uint32_t p{0}; p < count; ++p) {
      binary_reader keyfile{f.take(f.integer<uint32_t>())};
      auto key = keyfile.cstring();
      auto type = read_chassis_profile(resources.read(key));
      auto geometry = read_model(resources.read("dts/" + key.substr(4, key.size() - 8) + ".dts"));
      auto n = f.integer<uint32_t>();
      for(uint32_t i{0}; i < n; ++i) {
        auto label = key + " case " + std::to_string(i);
        vec3<int32_t> position;
        vec3<int32_t> eye;
        vec3<int16_t> angles;
        for(auto &x : position) {
          x = f.integer<int32_t>();
        }
        for(auto &x : angles) {
          x = f.integer<int16_t>();
        }
        for(auto &x : eye) {
          x = f.integer<int32_t>();
        }
        bool player = f.integer<uint8_t>();
        auto rate = f.integer<int16_t>();
        footstep_state state;
        for(auto &x : state.latches) {
          x = f.integer<uint8_t>();
        }
        state.shadows.resize(f.integer<uint8_t>());
        for(auto &s : state.shadows) {
          s.present = f.integer<uint8_t>();
        }
        animation_state animation;
        animation.sequence = f.integer<int16_t>();
        animation.request = f.integer<int16_t>();
        std::vector<model_transform> nodes(f.integer<uint16_t>());
        for(auto &t : nodes) {
          for(auto &x : t.basis) {
            x = f.integer<int16_t>();
          }
          t.type = f.integer<uint8_t>();
          t.flags = f.integer<uint8_t>();
          for(auto &x : t.translation) {
            x = f.integer<int32_t>();
          }
        }
        effects e;
        update_footsteps(state, type, geometry.roots[0], nodes, animation, position, angles, eye, player,
                         rate, e);
        auto check{[&]<typename T>(T value, std::string const &field){
          auto expected = f.integer<T>();
          if(value != expected) {
            f.fail(label + " " + field);
          }
        }};
        for(auto const &s : state.shadows) {
          if(s.present) {
            for(auto x : s.position) {
              check(x, "shadow position");
            }
            check(s.heading, "heading");
            check(uint8_t(s.cached), "cached");
            ++shadows;
          }
        }
        for(auto x : state.latches) {
          check(x, "latch");
        }
        check(uint8_t(e.events.size()), "event count");
        for(auto const &actual : e.events) {
          auto kind = f.integer<uint8_t>();
          std::vector<int64_t> expected{kind};
          if(!kind) {
            expected.push_back(f.integer<int16_t>());
            for(int j{0}; j < 3; ++j) {
              expected.push_back(f.integer<int32_t>());
            }
            ++sounds;
          } else {
            ++kicks;
          }
          if(expected != actual) {
            f.fail(label + " event");
          }
        }
        ++cases;
      }
    }
    f.require_end();
    std::cout << cases << " original footstep cases, " << shadows << " shadows, " << sounds << " sounds and "
              << kicks << " kicks match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

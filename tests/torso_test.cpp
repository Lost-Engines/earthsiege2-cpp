#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/torso.h"
#include "support/native_fixture.h"
using earthsiege2::binary_reader;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::resource_store;
using earthsiege2::torso_controller;
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and torso fixture"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "torso"};
    f.take(8);
    auto count = f.integer<uint16_t>();
    size_t total{0};
    for(size_t i{0}; i < count; ++i) {
      auto name = f.take(f.integer<uint8_t>());
      std::string key{reinterpret_cast<char const *>(name.data()), name.size()};
      auto profile = read_chassis_profile(resources.read(key));
      auto model = read_model(resources.read("dts/" + key.substr(4, key.size() - 8) + ".dts"));
      torso_controller torso{{&model.roots[0], nullptr, &profile}};
      auto cases = f.integer<uint16_t>();
      for(size_t j{0}; j < cases; ++j) {
        torso.state = {f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>(),
                       f.integer<int16_t>()};
        auto delta = f.integer<int16_t>(), turn = f.integer<int16_t>(), up = f.integer<int16_t>(),
             snap = f.integer<int16_t>();
        bool enabled = f.integer<uint8_t>();
        bool centre = f.integer<uint8_t>();
        if(centre) {
          torso.centre(delta);
        } else {
          std::optional<int16_t> target;
          if(enabled) {
            target = snap;
          }
          torso.twist(turn, delta, target);
          torso.pitch(up, delta, target);
        }
        earthsiege2::fixture::native_capture check{f, key + " " + std::to_string(j)};
        for(auto value :
            {torso.state.twist_rate, torso.state.pitch_rate, torso.state.twist, torso.state.pitch}) {
          check.check(value, f.integer<int16_t>(), "axis");
        }
        ++total;
      }
    }
    f.require_end();
    std::cout << total << " original torso control and centring steps match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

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
      throw std::runtime_error{"expected resources and original aim fixture"};
    }
    resource_store resources{argv[1]};
    auto bytes = read_file(argv[2]);
    binary_reader f{bytes};
    f.take(8);
    size_t total{0};
    auto profiles = f.integer<uint16_t>();
    for(unsigned i{0}; i < profiles; ++i) {
      auto name = f.take(f.integer<uint8_t>());
      std::string key{reinterpret_cast<char const *>(name.data()), name.size()};
      auto profile = read_chassis_profile(resources.read(key));
      auto model = read_model(resources.read("dts/" + key.substr(4, key.size() - 8) + ".dts"));
      torso_controller torso{{&model.roots[0], nullptr, &profile}};
      auto cases = f.integer<uint16_t>();
      for(unsigned j{0}; j < cases; ++j) {
        earthsiege2::fixture::native_capture check{f, key + " " + std::to_string(j)};
        auto body = check.frame();
        auto camera = check.frame();
        auto point = check.vector<int32_t>();
        torso.state = {f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>(),
                       f.integer<int16_t>()};
        auto delta = f.integer<int16_t>();
        int32_t range{0};
        auto errors = torso.track(point, body, camera, profile.field(100), delta, &range);
        for(auto value : {torso.state.twist_rate, torso.state.pitch_rate, torso.state.twist,
                          torso.state.pitch, errors[0], errors[1]}) {
          check.check(value, f.integer<int16_t>(), "aim");
        }
        check.check(range, f.integer<int32_t>(), "convergence");
        ++total;
      }
    }
    f.require_end();
    std::cout << total << " original world-point aiming steps match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

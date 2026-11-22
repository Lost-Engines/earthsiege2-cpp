#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/flight.h"
using earthsiege2::binary_reader;
using earthsiege2::flight_controller;
using earthsiege2::read_file;
using earthsiege2::read_flight_parameters;
using earthsiege2::resource_store;
using earthsiege2::vec3;
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original flight fixtures"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "flight"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2FLT01") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    size_t ticks{0};
    for(uint32_t i{0}; i < count; ++i) {
      binary_reader namefile{f.take(f.integer<uint32_t>())};
      auto key = namefile.cstring();
      vec3<int16_t> angles;
      for(auto &x : angles) {
        x = f.integer<int16_t>();
      }
      auto altitude = f.integer<int32_t>();
      auto speed = f.integer<int32_t>();
      auto throttle = f.integer<int16_t>();
      std::array<int32_t, 4> axes;
      std::array<bool, 4> damage;
      for(auto &x : axes) {
        x = f.integer<int32_t>();
      }
      for(auto &x : damage) {
        x = f.integer<uint8_t>();
      }
      auto delta = f.integer<int16_t>();
      bool lever = f.integer<uint8_t>();
      auto n = f.integer<uint32_t>();
      flight_controller controller{
          read_flight_parameters(resources.read(key)), angles, {0, 0, altitude}, speed, throttle};
      for(uint32_t j{0}; j < n; ++j) {
        controller.control(axes, damage, delta, lever);
        auto const &s{controller.state()};
        auto check{[&]<typename T>(T value, std::string const &field){
          auto expected = f.integer<T>();
          if(value != expected) {
            f.fail(key + " scenario " + std::to_string(i) + " tick " + std::to_string(j) + " " + field +
                   ": " + std::to_string(value) + " != " + std::to_string(expected));
          }
        }};
        for(auto x : s.body) {
          check(x, "body velocity");
        }
        for(auto x : s.world) {
          check(x, "world velocity");
        }
        for(auto x : s.rates) {
          check(x, "angular rates");
        }
        check(s.throttle, "throttle");
        for(auto x : s.angles) {
          check(x, "angles");
        }
        for(auto x : s.position) {
          check(x, "position");
        }
        for(auto x : s.inverse.basis) {
          check(x, "inverse basis");
        }
        check(s.inverse.type, "inverse type");
        for(auto x : s.inverse.translation) {
          check(x, "inverse translation");
        }
        check(s.bank_rate, "bank rate");
        ++ticks;
      }
    }
    f.require_end();
    std::cout << ticks << " original flight snapshots across " << count << " trajectories match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

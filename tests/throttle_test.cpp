#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/locomotion.h"
using earthsiege2::apply_throttle;
using earthsiege2::binary_reader;
using earthsiege2::normalise_chassis;
using earthsiege2::read_chassis_profile;
using earthsiege2::read_file;
using earthsiege2::resource_store;
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and native throttle fixture"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "throttle"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2THR01") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    size_t cases{0};
    for(uint32_t i{0}; i < count; ++i) {
      binary_reader name{f.take(f.integer<uint32_t>())};
      auto key = name.cstring();
      auto p = normalise_chassis(read_chassis_profile(resources.read(key)));
      auto expected = f.take(216);
      if(!std::equal(p.raw.begin(), p.raw.end(), expected.begin(), expected.end())) {
        f.fail(key + " normalized profile");
      }
      auto n = f.integer<uint32_t>();
      for(uint32_t j{0}; j < n; ++j) {
        auto throttle = f.integer<int16_t>(), steer = f.integer<int16_t>(), axis = f.integer<int16_t>(),
             mode = f.integer<int16_t>(), direction = f.integer<int16_t>();
        auto actual = apply_throttle(throttle, steer, axis, p, mode, direction);
        auto value = f.integer<int16_t>();
        auto turn = f.integer<int16_t>();
        auto speed = f.integer<int32_t>();
        bool dirty = f.integer<uint8_t>();
        if(actual.throttle != value || actual.steer != turn || actual.desired_speed != speed ||
           actual.dirty != dirty) {
          f.fail(key + " throttle " + std::to_string(j));
        }
        ++cases;
      }
    }
    f.require_end();
    std::cout << count << " original type records and " << cases << " throttle cases match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

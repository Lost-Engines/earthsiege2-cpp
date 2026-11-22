#include <cstdlib>
#include <iostream>
#include "simulation/weapons.h"
using earthsiege2::binary_reader;
using earthsiege2::charge_turbo;
using earthsiege2::read_file;
using earthsiege2::weapon_state;
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected turbo fixture"};
    }
    auto bytes = read_file(argv[1]);
    binary_reader r{bytes};
    r.take(8);
    auto count = r.integer<uint32_t>();
    for(unsigned i{0}; i < count; ++i) {
      weapon_state w;
      w.id = 31;
      w.charge = r.integer<int16_t>();
      w.turbo_engaged = r.integer<uint8_t>();
      w.destroyed = r.integer<uint8_t>();
      auto budget = r.integer<int16_t>();
      auto expected = r.integer<int16_t>();
      auto charge = r.integer<int16_t>();
      bool active = r.integer<uint8_t>();
      auto actual = charge_turbo(w, budget);
      if(actual != expected || w.charge != charge || w.turbo_engaged != active) {
        throw std::runtime_error{"turbo case " + std::to_string(i)};
      }
    }
    r.require_end();
    std::cout << count << " original turbo capacitor updates\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

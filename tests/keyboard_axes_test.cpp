#include <cstdlib>
#include <iostream>
#include "simulation/device_input.h"
using earthsiege2::binary_reader;
using earthsiege2::keyboard_axes;
using earthsiege2::read_file;
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected native fixture"};
    }
    auto data = read_file(argv[1]);
    binary_reader r{data};
    r.take(8);
    auto count = r.integer<uint32_t>();
    for(unsigned mask = 0; mask < count; ++mask) {
      std::array<bool, 14> held;
      for(size_t i = 0; i < held.size(); ++i) {
        held[i] = (mask >> i) & 1;
      }
      auto actual = keyboard_axes(held);
      for(auto v : actual) {
        if(v != r.integer<int16_t>()) {
          throw std::runtime_error{"keyboard axes differ: " + std::to_string(mask)};
      }
        }
    }
    r.require_end();
    std::cout << count << " original keyboard-axis combinations\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

#include "resources/binary_reader.h"
#include "simulation/fire_chain.h"
#include <iostream>
using namespace earthsiege2;
int main(int argc, char **argv) {
  try {
    if(argc != 2)
      throw std::runtime_error{"expected native fire chain fixture"};
    auto bytes = read_file(argv[1]);
    binary_reader r{bytes};
    auto magic = r.take(8);
    if(std::string(magic.begin(), magic.end()) != "ES2CHN01")
      throw std::runtime_error{"bad fixture"};
    auto count = r.integer<uint32_t>();
    for(unsigned i = 0; i < count; ++i) {
      int n = r.integer<int16_t>(), selected = r.integer<int16_t>(), direction = r.integer<int16_t>();
      std::vector<chain_mount> mounts;
      for(int k = 0; k < n; ++k)
        mounts.push_back({bool(r.integer<uint8_t>()), bool(r.integer<uint8_t>()), bool(r.integer<uint8_t>()),
                          r.integer<int8_t>()});
      int expected = r.integer<int16_t>();
      if(step_fire_chain(mounts, selected, direction) != expected)
        throw std::runtime_error{"fire chain " + std::to_string(i)};
    }
    r.require_end();
    std::cout << count << " original fire chain selection decisions\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

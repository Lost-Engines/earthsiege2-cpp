#include <cstdlib>
#include <iostream>
#include "simulation/firing.h"
using earthsiege2::binary_reader;
using earthsiege2::player_firing_line;
using earthsiege2::read_file;
using earthsiege2::vec3;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"expected original firing-line fixture"};
  }
  auto raw = read_file(argv[1]);
  binary_reader f{raw, "firing line"};
  auto magic = f.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2LIN01") {
    f.fail("magic");
  }
  auto cases = f.integer<uint32_t>();
  size_t total{0};
  for(uint32_t i{0}; i < cases; ++i) {
    vec3<int32_t> position;
    vec3<int32_t> target;
    for(auto &v : position) {
      v = f.integer<int32_t>();
    }
    auto heading = f.integer<int16_t>();
    auto twist = f.integer<int16_t>();
    bool selected = f.integer<uint8_t>();
    bool fired = f.integer<uint8_t>();
    for(auto &v : target) {
      v = f.integer<int32_t>();
    }
    auto points =
        player_firing_line(position, heading, twist, selected ? std::optional{target} : std::nullopt, fired);
    auto count = f.integer<uint8_t>();
    if(points.size() != count) {
      f.fail("count at case " + std::to_string(i));
    }
    for(auto const &point : points) {
      for(auto coordinate : point) {
        if(coordinate != f.integer<int32_t>()) {
          f.fail("point at case " + std::to_string(i));
        }
      }
    }
    total += count;
  }
  f.require_end();
  std::cout << cases << " native firing-line cases and " << total << " points match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

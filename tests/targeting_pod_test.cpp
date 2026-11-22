#include <array>
#include <cstdlib>
#include <iostream>
#include "resources/binary_reader.h"
#include "simulation/targeting_pod.h"
using earthsiege2::binary_reader;
using earthsiege2::read_file;
using earthsiege2::targeting_pod;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"fixture required"};
  }
  auto raw = read_file(argv[1]);
  binary_reader f{raw};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2POD02") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  int histories = word();
  int steps = word();
  for(int i{0}; i < histories; ++i) {
    targeting_pod p;
    for(int j{0}; j < steps; ++j) {
      int op = word();
      int kind = word();
      int mask = word();
      int damage = word();
      int16_t delta = int16_t(word());
      std::array<int16_t, 29> active;
      for(unsigned k{0}; k < 29; ++k) {
        active[k] = bool(mask & (1 << k));
      }
      if(op == 1) {
        p.reset(kind == 0);
      }
      std::span<int16_t const> occupied = kind == 2 ? std::span<int16_t const>{} : active;
      if(op == 2) {
        p.cycle(occupied, kind == 0);
      }
      auto aim = p.resolve(occupied, damage, delta, kind == 0);
      std::array actual{int(p.cursor),
                        p.component,
                        p.decay,
                        aim ? *aim * 100 : 1234,
                        aim ? *aim * 200 : 2345,
                        aim ? *aim * 300 : 3456,
                        int(aim.has_value()),
                        aim.value_or(-77)};
      for(unsigned k{0}; k < actual.size(); ++k) {
        int expected = word();
        if(actual[k] != expected) {
          throw std::runtime_error{"history " + std::to_string(i) + " step " + std::to_string(j) + " field " +
                                   std::to_string(k) + ": " + std::to_string(actual[k]) +
                                   " != " + std::to_string(expected)};
        }
      }
    }
  }
  f.require_end();
  std::cout << histories * steps
            << " original targeting pod reset/cycle/resolve steps match both retail builds\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

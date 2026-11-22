#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/sound_catalog.h"
using earthsiege2::binary_reader;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_string_groups;
using earthsiege2::resource_store;
using earthsiege2::sound_catalog;
using earthsiege2::sound_request;
using earthsiege2::vec3;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"game and fixture required"};
  }
  resource_store r{argv[1]};
  auto groups = read_string_groups(r.read("str/sounds.str"));
  sound_catalog catalog{groups.at(0)};
  auto raw = read_file(argv[2]);
  binary_reader f{raw};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2SND01") {
    throw std::runtime_error{"sound fixture signature"};
  }
  auto integer{[&]{return f.integer<int32_t>();}};
  int histories = integer();
  int steps = integer();
  for(int h{0}; h < histories; ++h) {
    random_state random;
    for(int j{0}; j < steps; ++j) {
      int kind = integer();
      int id = integer();
      vec3<int32_t> point;
      for(auto &v : point) {
        v = integer();
      }
      catalog.music = integer();
      catalog.effects = integer();
      catalog.category_volume = integer();
      int count = integer();
      std::vector<sound_request> actual;
      if(kind == 2) {
        catalog.place(id, point, actual);
      } else {
        actual = catalog.play(id, kind ? std::optional{point} : std::nullopt, random);
      }
      if(actual.size() != size_t(count)) {
        throw std::runtime_error{"sound operation count at " + std::to_string(h) + ":" + std::to_string(j)};
      }
      for(auto const &a : actual) {
        int op = integer();
        int who = integer();
        int value = integer();
        if(int(a.operation) != op || a.id != who || a.value != value) {
          throw std::runtime_error{"sound operation at " + std::to_string(h) + ":" + std::to_string(j) +
                                   " got " + std::to_string(int(a.operation)) + "," + std::to_string(a.id) +
                                   "," + std::to_string(a.value) + " expected " + std::to_string(op) + "," +
                                   std::to_string(who) + "," + std::to_string(value)};
        }
      }
    }
    for(auto v : random.snapshot().words) {
      if(v != f.integer<uint16_t>()) {
        throw std::runtime_error{"sound RNG table differs"};
      }
    }
    if(random.snapshot().first != f.integer<uint8_t>() || random.snapshot().second != f.integer<uint8_t>()) {
      throw std::runtime_error{"sound RNG cursors differ"};
    }
  }
  f.require_end();
  std::cout << histories * steps << " native catalog sound requests match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

#include <cstdlib>
#include <iostream>
#include "render/heads_down_state.h"
#include "resources/resource_store.h"
using earthsiege2::binary_reader;
using earthsiege2::heads_down_marker;
using earthsiege2::paint_heads_down_marker;
using earthsiege2::read_bitmaps;
using earthsiege2::read_file;
using earthsiege2::resource_store;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"game and fixture required"};
  }
  resource_store resources{argv[1]};
  auto icons = read_bitmaps(resources.read("hba/icons.hba"));
  auto data = read_file(argv[2]);
  binary_reader r{data};
  r.take(8);
  auto word{[&]{return r.integer<int32_t>();}};
  int count = word();
  for(int i{0}; i < count; ++i) {
    heads_down_marker m;
    m.frame = word();
    m.kind = word();
    m.extent = word();
    m.nominal = word();
    m.heading = uint16_t(word());
    m.destroyed = word();
    m.active = word();
    m.distance = word();
    m.scale = word();
    m.point = {word(), word()};
    int half = word();
    int commands = word();
    std::vector<std::vector<int>> expected;
    for(int j{0}; j < commands; ++j) {
      int n = word();
      std::vector<int> c;
      while(n--) {
        c.push_back(word());
      }
      expected.push_back(c);
    }
    auto got = paint_heads_down_marker(m, icons);
    if(got.half != half || got.commands != expected) {
      for(auto const &c : got.commands) {
        std::cerr << "got ";
        for(int v : c) {
          std::cerr << v << ",";
        }
        std::cerr << "\n";
      }
      for(auto const &c : expected) {
        std::cerr << "expected ";
        for(int v : c) {
          std::cerr << v << ",";
        }
        std::cerr << "\n";
      }
      throw std::runtime_error{"marker " + std::to_string(i)};
    }
  }
  r.require_end();
  std::cout << count << " original map-marker paint plans agree\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

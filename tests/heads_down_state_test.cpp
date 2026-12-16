#include <cstdlib>
#include <iostream>
#include "render/heads_down_state.h"
#include "resources/binary_reader.h"
using earthsiege2::binary_reader;
using earthsiege2::heads_down_map_state;
using earthsiege2::queue_cockpit_view;
using earthsiege2::read_file;
using earthsiege2::rectangle;
using earthsiege2::vec2;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"fixture required"};
  }
  auto edge = [](int view, int x, int y){return earthsiege2::cockpit_edge(view, 474, x, y);};
  if(edge(0, 0, 479) != 0 || edge(0, 639, 473) != 0 || edge(0, 10, 472) != 5 ||
     edge(0, 11, 472) != -1 || edge(0, 628, 100) != -1 || edge(0, 629, 100) != 4 ||
     edge(1, 40, 5) != 1 || edge(1, 40, 6) != -1 || edge(2, 9, 80) != 6 ||
     edge(2, 10, 80) != -1 || edge(3, 630, 70) != 6 || edge(3, 629, 70) != -1 ||
     edge(4, 0, 479) != -1 || edge(0, -1, 0) != -1) {
    throw std::runtime_error{"cockpit edge hit regions"};
  }
  auto data = read_file(argv[1]);
  binary_reader r{data};
  auto magic = r.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2HDD02") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return r.integer<int32_t>();}};
  int gates = word();
  for(int i{0}; i < gates; ++i) {
    int current = word();
    int pending = word();
    int command = word();
    int expected = word();
    if(queue_cockpit_view(current, pending, command) != expected) {
      throw std::runtime_error{"view gate " + std::to_string(i)};
    }
  }
  int histories = word();
  int steps = word();
  for(int h{0}; h < histories; ++h) {
    heads_down_map_state s;
    s.bounds = {word(), word(), word(), word()};
    s.half = {word(), word()};
    s.full = word();
    s.scale = word();
    s.centre = {word(), word()};
    s.pan = {word(), word()};
    s.recompute_step();
    for(int i{0}; i < steps; ++i) {
      int op = word();
      if(op < 2) {
        s.zoom(op == 0);
      } else if(op < 6) {
        s.move(op >= 4, op == 2 || op == 5 ? -1 : 1);
      } else {
        s.clamp();
      }
      std::array values{s.centre[0], s.centre[1], s.scale, s.pan[0], s.pan[1], s.pan_step};
      for(size_t j{0}; j < values.size(); ++j) {
        auto want = word();
        if(values[j] != want) {
          throw std::runtime_error{"map " + std::to_string(h) + " step " + std::to_string(i) + " field " +
                                   std::to_string(j) + ": " + std::to_string(values[j]) +
                                   " != " + std::to_string(want)};
        }
      }
    }
  }
  int constructors = word();
  for(int i{0}; i < constructors; ++i) {
    rectangle bounds{word(), word(), word(), word()};
    vec2<int32_t> half{word(), word()};
    std::array expected{word(), word(), word()};
    heads_down_map_state s;
    s.configure(bounds, half);
    if(std::array{s.full, s.scale, s.pan_step} != expected) {
      throw std::runtime_error{"map constructor " + std::to_string(i)};
    }
  }
  r.require_end();
  std::cout << gates << " view gates and " << histories * steps << " map updates and " << constructors << " constructor fits match original\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

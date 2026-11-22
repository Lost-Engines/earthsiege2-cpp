#include <cstdlib>
#include <iostream>
#include "render/mfd_status.h"
using earthsiege2::attributed_string;
using earthsiege2::binary_reader;
using earthsiege2::paint_status;
using earthsiege2::read_file;
using earthsiege2::read_paper_doll;
using earthsiege2::status_page;
using earthsiege2::status_subject;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"fixture required"};
  }
  auto raw = read_file(argv[1]);
  binary_reader f{raw};
  auto m = f.take(8);
  if(std::string(m.begin(), m.end()) != "ES2PODH1") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  int count = word();
  std::array<uint8_t, 27> colours;
  for(auto &c : colours) {
    c = uint8_t(word());
  }
  std::vector<std::vector<attributed_string>> strings(29);
  for(auto &g : strings) {
    g.resize(5);
  }
  int total{0};
  for(int i{0}; i < count; ++i) {
    auto pdg = read_paper_doll(f.take(word()));
    int cases = word();
    for(int j{0}; j < cases; ++j) {
      status_subject s;
      s.present = true;
      s.side = word();
      bool enabled = word();
      bool scrambled = word();
      int component = word();
      if(enabled) {
        s.target_component = component;
      }
      status_page page;
      paint_status(page, s, {&pdg.views.at(2), {}}, {}, {90, 26, 190, 116}, scrambled, colours, strings);
      std::vector<std::array<int, 5>> actual;
      std::vector<std::array<int, 5>> expected;
      for(auto const &c : page.drawing) {
        if(c.kind == 3) {
          actual.push_back({c.colour, c.area.left, c.area.top, c.area.right, c.area.bottom});
        }
      }
      int outlines = word();
      for(int k{0}; k < outlines; ++k) {
        expected.push_back({word(), word(), word(), word(), word()});
      }
      if(actual != expected) {
        for(auto const &r : actual) {
          for(auto v : r) {
            std::cerr << v << ' ';
          }
          std::cerr << " actual\n";
        }
        for(auto const &r : expected) {
          for(auto v : r) {
            std::cerr << v << ' ';
          }
          std::cerr << " expected\n";
        }
        std::cerr << "side " << s.side << " enabled " << enabled << "\n";
        throw std::runtime_error{"PDG " + std::to_string(i) + " component " + std::to_string(component) +
                                 " highlight differs"};
      }
    }
    total += cases;
  }
  f.require_end();
  std::cout << total << " original component outline plans match across " << count << " diagrams\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

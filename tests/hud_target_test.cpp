#include <cstdlib>
#include <iostream>
#include "render/hud_target.h"
#include "resources/resource_store.h"
using earthsiege2::binary_reader;
using earthsiege2::hud_target_input;
using earthsiege2::read_bitmaps;
using earthsiege2::read_file;
using earthsiege2::resource_store;
using earthsiege2::target_indicator;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"data and HUD target fixture required"};
  }
  resource_store resources{argv[1]};
  auto sprites = read_bitmaps(resources.read("hba/hud.hba"));
  auto fixture = read_file(argv[2]);
  binary_reader f{fixture};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2HUDT2") {
    throw std::runtime_error{"HUD target fixture header"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  auto read{[&](auto &v){
    for(auto &x : v) {
      x = word();
    }
  }};
  int count = word();
  for(int i{0}; i < count; ++i) {
    hud_target_input c;
    read(c.world_delta);
    read(c.player_delta);
    read(c.view_point);
    read(c.projection.centre);
    read(c.reticle);
    c.area = {word(), word(), word(), word()};
    c.projection.perspective_shift = word();
    c.projection.near_distance = word();
    c.radius = word();
    c.coordinate_shift = word();
    c.selected = word();
    c.armed = word();
    c.locked = word();
    c.component = word();
    std::vector<std::vector<int32_t>> expected;
    std::vector<std::vector<int32_t>> actual;
    int n = word();
    for(int j{0}; j < n; ++j) {
      std::vector<int32_t> row(word());
      read(row);
      expected.push_back(row);
    }
    for(auto const &d : target_indicator(c, sprites)) {
      if(d.sprite >= 0) {
        actual.push_back({0, d.sprite, d.points[0][0], d.points[0][1], d.flags, d.canvas});
      } else {
        std::vector<int32_t> row{1, d.colour, d.canvas};
        for(auto p : d.points) {
          row.insert(row.end(), p.begin(), p.end());
        }
        actual.push_back(row);
      }
    }
    if(actual != expected) {
      std::cerr << "case " << i << "\n";
      for(auto const &rows : {actual, expected}) {
        for(auto const &row : rows) {
          for(auto x : row) {
            std::cerr << x << ' ';
          }
          std::cerr << '\n';
        }
        std::cerr << "---\n";
      }
      throw std::runtime_error{"HUD target mismatch"};
    }
  }
  std::cout << count << " original target HUD drawing sequences match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "render/terrain_region.h"

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::camera_projection;
  using earthsiege2::read_file;
  using earthsiege2::terrain_cell_order;
  using earthsiege2::terrain_region;
  using earthsiege2::vec2;
  using earthsiege2::vec3;
  try {
    if(argc != 2) throw std::runtime_error{"expected region fixtures"};
    auto const data{read_file(argv[1])};
    binary_reader file{data};
    auto const cases{file.integer<uint32_t>()};
    terrain_region region;
    size_t cells{0};
    for(unsigned int i{0}; i < cases; ++i) {
      if(file.integer<int32_t>()) region = {};
      int const width{file.integer<int32_t>()};
      int const height{file.integer<int32_t>()};
      int const columns{file.integer<int32_t>()};
      int const rows{file.integer<int32_t>()};
      int const shift{file.integer<int32_t>()};
      int const highest{file.integer<int32_t>()};
      int const detail{file.integer<int32_t>()};
      vec3<int32_t> position;
      vec3<int16_t> angles;
      for(auto &v : position) v = file.integer<int32_t>();
      for(auto &v : angles) v = file.integer<int32_t>();
      bool const visible{file.integer<int32_t>() != 0};
      int const radius{file.integer<int32_t>()};
      std::vector<vec2<int32_t>> polygon(file.integer<uint32_t>());
      for(auto &p : polygon) {
        for(auto &v : p) v = file.integer<int32_t>();
      }
      vec3<int32_t> origin;
      vec3<int32_t> step_x;
      vec3<int32_t> step_y;
      for(auto &v : origin) v = file.integer<int32_t>();
      for(auto &v : step_x) v = file.integer<int32_t>();
      for(auto &v : step_y) v = file.integer<int32_t>();
      std::vector<vec2<int32_t>> expected(file.integer<uint32_t>());
      for(auto &p : expected) {
        for(auto &v : p) v = file.integer<int32_t>();
      }
      camera_projection projection;
      projection.perspective_shift = width == 320 ? 8 : 9;
      projection.centre = {width / 2, height / 2};
      region.update(columns, rows, shift, highest, position, angles, projection, {0, 0, width - 1, height - 1}, detail);
      auto const fail{[&](std::string const &what){
        throw std::runtime_error{"terrain region " + std::to_string(i) + ": " + what + " differs"};
      }};
      if(region.visible != visible || region.radius != radius) fail("visibility or radius");
      if(region.origin != origin || region.step_x != step_x || region.step_y != step_y) fail("grid transform");
      if(region.polygon != polygon) {
        for(auto const &p : region.polygon) std::cerr << p[0] << ',' << p[1] << ' ';
        std::cerr << "actual\n";
        for(auto const &p : polygon) std::cerr << p[0] << ',' << p[1] << ' ';
        std::cerr << "expected\n";
        fail("clipped polygon");
      }
      int const heading{angles[2] == -32768 ? 32767 : std::abs(angles[2])};
      auto const actual{visible ? terrain_cell_order(region.polygon, {position[0] >> shift, position[1] >> shift}, heading > 8192 && heading < 24576) : std::vector<vec2<int32_t>>{}};
      if(actual != expected) {
        size_t j{0};
        while(j < actual.size() && j < expected.size() && actual[j] == expected[j]) ++j;
        std::cerr << "visit " << j << ", counts " << actual.size() << '/' << expected.size() << '\n';
        if(j < actual.size()) std::cerr << actual[j][0] << ',' << actual[j][1] << " actual\n";
        if(j < expected.size()) std::cerr << expected[j][0] << ',' << expected[j][1] << " expected\n";
        fail("cell walk");
      }
      cells += actual.size();
    }
    file.require_end();
    std::cout << cases << " original visible regions and " << cells << " ordered terrain visits match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

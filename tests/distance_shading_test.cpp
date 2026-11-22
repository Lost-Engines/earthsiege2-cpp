#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "render/distance_shading.h"
#include "resources/resource_store.h"

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::distance_shading;
  using earthsiege2::read_file;
  using earthsiege2::read_world_settings;
  using earthsiege2::resource_store;
  try {
    if(argc != 3) throw std::runtime_error{"expected resources and distance-shading fixtures"};
    resource_store resources{argv[1]};
    std::vector<distance_shading> worlds;
    for(int i{0}; i < 10; ++i) {
      worlds.emplace_back(
        read_world_settings(resources.read("wld/world" + std::to_string(i) + ".wld")), resources.read("dat/shades.dat"));
    }
    auto const data{read_file(argv[2])};
    binary_reader file{data};
    auto const count{file.integer<uint32_t>()};
    for(unsigned int i{0}; i < count; ++i) {
      auto const world{file.integer<int32_t>()};
      auto const tag{file.integer<int32_t>()};
      auto const radius{file.integer<int32_t>()};
      auto const distance{file.integer<int32_t>()};
      auto const band{file.integer<int32_t>()};
      auto const ranges{file.integer<int32_t>()};
      auto const &shading{worlds.at(world)};
      std::vector<std::array<int16_t, 3>> expected;
      for(int j{0}; j < ranges; ++j) {
        std::array<int16_t, 3> range;
        for(auto &v : range) v = file.integer<int16_t>();
        expected.push_back(range);
      }
      if(shading.band(tag, distance, radius) != static_cast<size_t>(band) ||
         shading.selected_ranges(tag, distance, radius) != expected) {
        throw std::runtime_error{"distance-shading case " + std::to_string(i) + " differs"};
      }
    }
    file.require_end();
    std::cout << count << " original distance bands and palette bindings match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/structure_health.h"
using earthsiege2::binary_reader;
using earthsiege2::read_file;
using earthsiege2::read_structure_types;
using earthsiege2::resource_store;
using earthsiege2::structure_uses_collision_sphere;
using earthsiege2::structure_uses_collision_volume;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"expected resources and native structure collision fixture"};
  }
  resource_store resources{argv[1]};
  auto types = read_structure_types(resources.read("dat/bases.dat"));
  auto raw = read_file(argv[2]);
  binary_reader f{raw, "structure collision state"};
  auto magic = f.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2BCL02") {
    f.fail("magic");
  }
  auto cases = f.integer<uint32_t>();
  for(uint32_t i = 0; i < cases; ++i) {
    auto id = f.integer<int32_t>();
    bool dead = f.integer<int32_t>();
    auto stages = int16_t(f.integer<int32_t>());
    bool excluded = f.integer<int32_t>();
    auto radius = f.integer<int32_t>();
    bool volume = f.integer<int32_t>();
    auto selected = f.integer<int32_t>();
    bool probe = f.integer<int32_t>();
    auto const &t = types.at(id);
    auto actual_radius = structure_uses_collision_sphere(t, dead, stages) ? t.hit_radius : 0;
    bool actual_volume = !excluded && structure_uses_collision_volume(t, dead, stages);
    if(actual_radius != radius || actual_volume != volume || int(actual_volume) != selected ||
       !structure_uses_collision_sphere(t, dead, stages) != probe) {
      f.fail("case " + std::to_string(i));
    }
  }
  f.require_end();
  std::cout << cases << " original building collision states match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

#include "collision.h"
namespace earthsiege2 {
namespace {
auto read(binary_reader &f)->std::vector<collision_node> {
  std::vector<collision_node> result(f.integer<uint16_t>());
  for(auto &n : result) {
    n.part = f.integer<int16_t>();
    n.clusters.resize(f.integer<uint16_t>());
    for(auto &c : n.clusters) {
      c.component = f.integer<int16_t>();
      c.spheres.resize(f.integer<uint16_t>());
      for(auto &s : c.spheres) {
        for(auto &x : s) {
          x = f.integer<int16_t>();
        }
      }
    }
  }
  return result;
}
} // anonymous namespace
auto read_collision_model(bytes data)->std::vector<collision_node> {
  binary_reader f{data, "collision model"};
  auto result = read(f);
  f.require_end();
  return result;
}
auto read_collision_library(bytes data)->std::vector<std::vector<collision_node>> {
  binary_reader f{data, "collision library"};
  std::vector<std::vector<collision_node>> result;
  while(f.remaining()) {
    result.push_back(read(f));
  }
  return result;
}
} // namespace earthsiege2

#include <cstdlib>
#include <iostream>
#include <map>
#include "resources/resource_store.h"
#include "simulation/collision_geometry.h"
#include "simulation/model_instance.h"
using earthsiege2::binary_reader;
using earthsiege2::cluster_bound;
using earthsiege2::collision_geometry;
using earthsiege2::collision_heightfield;
using earthsiege2::collision_node;
using earthsiege2::component_hit;
using earthsiege2::grid_height;
using earthsiege2::grid_ray;
using earthsiege2::model_instance;
using earthsiege2::model_part;
using earthsiege2::model_resource;
using earthsiege2::model_transform;
using earthsiege2::read_collision_library;
using earthsiege2::read_collision_model;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::read_weapon_templates;
using earthsiege2::resource_store;
using earthsiege2::shape_part;
using earthsiege2::vec3;
namespace {
auto text(binary_reader &f)->std::string {
  binary_reader s{f.take(f.integer<uint32_t>())};
  return s.cstring();
}
auto transform(binary_reader &f)->model_transform {
  model_transform t;
  for(auto &x : t.basis) {
    x = f.integer<int16_t>();
  }
  t.type = f.integer<uint8_t>();
  t.flags = f.integer<uint8_t>();
  for(auto &x : t.translation) {
    x = f.integer<int32_t>();
  }
  return t;
}
auto point(binary_reader &f)->vec3<int32_t> {
  vec3<int32_t> p;
  for(auto &x : p) {
    x = f.integer<int32_t>();
  }
  return p;
}
auto grid_result(binary_reader &f)->std::optional<vec3<int32_t>> {
  if(f.integer<uint8_t>()) {
    return point(f);
  }
  return {};
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original collision fixtures"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "collision"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2COL01") {
      f.fail("magic");
    }
    std::map<std::string, model_resource> libraries;
    auto shape{[&](std::string const &key, size_t root)->model_part const & {
      if(!libraries.contains(key)) {
        libraries.emplace(key, read_model(resources.read(key)));
      }
      return libraries.at(key).roots.at(root);
    }};
    auto bases = read_collision_library(resources.read("dat/basecol.dat"));
    auto weapons = read_weapon_templates(resources.read("dat/weapons.dat"));
    auto count = f.integer<uint32_t>();
    size_t rays{0};
    size_t bounds{0};
    size_t heights{0};
    size_t volumes{0};
    for(uint32_t m{0}; m < count; ++m) {
      auto key = text(f);
      auto model = text(f);
      auto root = f.integer<int16_t>();
      std::vector<collision_node> source;
      if(key.starts_with("base/")) {
        source = bases.at(size_t(std::stoi(key.substr(5))));
      } else if(key.starts_with("weapon/")) {
        auto cluster = weapons.at(size_t(std::stoi(key.substr(7)))).collision;
        cluster.component = 0;
        source.push_back({-1, {std::move(cluster)}});
      } else {
        source = read_collision_model(resources.read(key));
      }
      auto expected_bounds = f.integer<uint16_t>();
      size_t seen{0};
      for(auto const &n : source) {
        for(auto const &c : n.clusters) {
          auto b = cluster_bound(c.spheres);
          for(auto x : b) {
            if(f.integer<int16_t>() != x) {
              f.fail(key + " bound");
            }
          }
          ++seen;
        }
      }
      if(seen != expected_bounds) {
        f.fail(key + " bounds count");
      }
      bounds += seen;
      collision_geometry geometry{source};
      model_part empty;
      auto const &part{model.empty() ? empty : shape(model, root)};
      std::vector<model_transform> nodes;
      if(auto const *s = std::get_if<shape_part>(&part.content)) {
        model_instance pose{*s};
        nodes.assign(pose.transforms().begin(), pose.transforms().end());
      }
      auto n = f.integer<uint16_t>();
      for(uint16_t i{0}; i < n; ++i) {
        auto frame = transform(f);
        auto limit = f.integer<int32_t>();
        auto slack = f.integer<int16_t>();
        std::vector<int16_t> health(f.integer<uint16_t>());
        for(auto &x : health) {
          x = f.integer<uint8_t>();
        }
        std::optional<component_hit> expected;
        if(f.integer<uint8_t>()) {
          expected = component_hit{f.integer<int32_t>(), f.integer<int16_t>()};
        }
        auto actual = geometry.hit(part, nodes, frame, limit, slack, health);
        if(actual != expected) {
          f.fail(key + " hit " + std::to_string(i));
        }
        ++rays;
      }
    }
    count = f.integer<uint32_t>();
    for(uint32_t i{0}; i < count; ++i) {
      std::vector<std::array<int16_t, 4>> spheres(f.integer<uint16_t>());
      for(auto &s : spheres) {
        for(auto &x : s) {
          x = f.integer<int16_t>();
        }
      }
      auto b = cluster_bound(spheres);
      for(auto x : b) {
        if(f.integer<int16_t>() != x) {
          f.fail("synthetic bound " + std::to_string(i));
        }
      }
      ++bounds;
    }
    count = f.integer<uint32_t>();
    for(uint32_t i{0}; i < count; ++i) {
      auto key = text(f);
      auto root = f.integer<int16_t>();
      auto n = f.integer<uint16_t>();
      auto const &grid{*std::get<shape_part>(shape(key, root).content).collision};
      for(uint16_t j{0}; j < n; ++j) {
        auto a = point(f);
        auto radius = f.integer<int16_t>();
        auto height = f.integer<int32_t>();
        if(grid_height(grid, a, radius) != height) {
          f.fail(key + " root " + std::to_string(root) + " height " + std::to_string(j));
        }
        ++heights;
        auto b = point(f);
        radius = f.integer<int16_t>();
        auto expected = grid_result(f);
        if(grid_ray(grid, a, b, radius) != expected) {
          f.fail(key + " root " + std::to_string(root) + " volume ray " + std::to_string(j));
        }
        ++volumes;
      }
    }
    collision_heightfield grid;
    grid.size = {2, 2};
    grid.origin = {1, 1};
    grid.cell_shift = 9;
    grid.heights[255] = 1000;
    grid.cells = {255, 255, 255, 255};
    count = f.integer<uint32_t>();
    for(uint32_t i{0}; i < count; ++i) {
      auto a = point(f);
      auto b = point(f);
      auto radius = f.integer<int16_t>();
      auto expected = grid_result(f);
      if(grid_ray(grid, a, b, radius) != expected) {
        f.fail("volume boundary " + std::to_string(i));
      }
      ++volumes;
    }
    f.require_end();
    std::cout << bounds << " original cluster bounds, " << rays << " articulated rays, " << heights
              << " building heights and " << volumes << " volume rays match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

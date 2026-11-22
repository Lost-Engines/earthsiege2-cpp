#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "resources/binary_writer.h"
#include "resources/resource_store.h"
#include "simulation/terrain.h"
using earthsiege2::binary_reader;
using earthsiege2::binary_writer;
using earthsiege2::bitmap;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_material_table;
using earthsiege2::resource_store;
using earthsiege2::terrain;
using earthsiege2::vec3;
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and native terrain rays"};
    }
    resource_store resources{argv[1]};
    auto data = read_file(argv[2]);
    binary_reader f{data, "terrain rays"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const*>(magic.data()), 8} != "ES2RAY01") {
      f.fail("magic");
    }
    auto materials = read_material_table(resources.read("dat/mat0.dat"));
    auto grids = f.integer<uint32_t>();
    size_t rays{0};
    size_t normals{0};
    for(uint32_t i{0}; i < grids; ++i) {
      binary_reader namefile{f.take(f.integer<uint32_t>())};
      auto name = namefile.cstring();
      auto const width{f.integer<int32_t>()};
      auto const height{f.integer<int32_t>()};
      auto const shift{f.integer<int32_t>()};
      auto const scale{f.integer<int32_t>()};
      auto const cells{f.take(static_cast<size_t>(width) * height)};
      bitmap image{static_cast<unsigned int>(width), static_cast<unsigned int>(height), 0, {}};
      image.pixels.resize(cells.size());
      for(int y{0}; y < height; ++y) {
        std::ranges::copy(cells.subspan(size_t(y) * width, width),
                          image.pixels.begin() + size_t(height - y - 1) * width);
      }
      binary_writer header;
      header.integer<int32_t>(width);
      header.integer<int32_t>(height);
      header.integer<int32_t>(shift);
      header.integer<int32_t>(scale);
      auto bytes = header.take();
      random_state random;
      terrain ground{bytes, image, materials.materials, random};
      auto n = f.integer<uint32_t>();
      for(uint32_t j{0}; j < n; ++j) {
        vec3<int32_t> a;
        vec3<int32_t> b;
        for(auto &x : a) {
          x = f.integer<int32_t>();
        }
        for(auto &x : b) {
          x = f.integer<int32_t>();
        }
        bool slope = f.integer<uint8_t>();
        bool hit = f.integer<uint8_t>();
        std::optional<vec3<int32_t>> expected;
        if(hit) {
          expected.emplace();
          for(auto &x : *expected) {
            x = f.integer<int32_t>();
          }
        }
        auto actual = ground.ray(a, b, slope);
        if(actual != expected) {
          std::cerr << name << " ray " << j << " slope=" << slope << " expected ";
          if(expected) {
            for(auto x : *expected) {
              std::cerr << x << ' ';
            }
          } else {
            std::cerr << "none";
          }
          std::cerr << " actual ";
          if(actual) {
            for(auto x : *actual) {
              std::cerr << x << ' ';
            }
          } else {
            std::cerr << "none";
          }
          std::cerr << '\n';
          f.fail("ray");
        }
        ++rays;
      }
      n = f.integer<uint32_t>();
      for(uint32_t j{0}; j < n; ++j) {
        auto x = f.integer<int32_t>();
        auto y = f.integer<int32_t>();
        std::optional<vec3<int16_t>> expected;
        if(f.integer<uint8_t>()) {
          expected.emplace();
          for(auto &v : *expected) {
            v = f.integer<int16_t>();
          }
        }
        if(ground.normal_at(x, y) != expected) {
          f.fail(name + " normal at " + std::to_string(x) + "," + std::to_string(y));
        }
        ++normals;
      }
    }
    f.require_end();
    std::cout << rays << " v1.1 terrain rays and " << normals << " surface normals match over " << grids
              << " grids\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

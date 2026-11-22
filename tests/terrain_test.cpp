#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "resources/binary_writer.h"
#include "resources/resource_store.h"
#include "simulation/terrain.h"

namespace {
auto packed(earthsiege2::terrain const &ground)->std::vector<uint8_t> {
  earthsiege2::binary_writer data;
  for(auto const &cell : ground.surface_data()) {
    data.integer<uint8_t>(cell.height);
    for(auto v : cell.near_normal) data.integer<int16_t>(v);
    for(auto v : cell.far_normal) data.integer<int16_t>(v);
    data.integer<uint8_t>(cell.near_shade);
    data.integer<uint8_t>(cell.far_shade);
    data.integer<uint8_t>(cell.diagonal | (cell.material << 2));
  }
  return data.take();
}
} // anonymous namespace

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::binary_writer;
  using earthsiege2::crc32;
  using earthsiege2::random_state;
  using earthsiege2::read_base_formations;
  using earthsiege2::read_bitmaps;
  using earthsiege2::read_file;
  using earthsiege2::read_material_table;
  using earthsiege2::resource_store;
  using earthsiege2::terrain;
  try {
    if(argc != 3) throw std::runtime_error{"expected resources and terrain fixtures"};
    resource_store resources{argv[1]};
    auto const data{read_file(argv[2])};
    binary_reader file{data};
    auto const materials{read_material_table(resources.read("dat/mat0.dat"))};
    auto const formations{read_base_formations(resources.read("dat/bforms.dat"))};
    auto const zones{file.integer<uint32_t>()};
    size_t queries{0};
    for(unsigned int i{0}; i < zones; ++i) {
      binary_reader name{file.take(file.integer<uint32_t>())};
      auto const key{name.cstring()};
      auto const stem{key.substr(4, key.size() - 8)};
      random_state random;
      terrain ground{resources.read(key), read_bitmaps(resources.read("dba/" + stem + ".dba")).at(0), materials.materials, random};
      if(crc32(packed(ground)) != file.integer<uint32_t>()) {
        auto const dump{packed(ground)};
        std::ofstream output{"terrain-failed.raw", std::ios::binary};
        output.write(reinterpret_cast<char const *>(dump.data()), dump.size());
        throw std::runtime_error{key + " terrain array differs"};
      }
      auto const count{file.integer<uint32_t>()};
      for(unsigned int q{0}; q < count; ++q) {
        auto const x{file.integer<int32_t>()};
        auto const y{file.integer<int32_t>()};
        auto const height{file.integer<int32_t>()};
        auto const actual{ground.height_at(x, y)};
        if(actual != height) throw std::runtime_error{key + " height differs at " + std::to_string(x) + "," + std::to_string(y) + ": " + std::to_string(actual) + " vs " + std::to_string(height)};
        ++queries;
      }
    }
    auto const pads{file.integer<uint32_t>()};
    for(unsigned int i{0}; i < pads; ++i) {
      auto const shift{file.integer<uint32_t>()};
      auto const formation{file.integer<uint32_t>()};
      auto const marks{file.integer<uint32_t>()};
      auto const expected{file.integer<uint32_t>()};
      auto const source{resources.read("dat/zone123.dat")};
      binary_reader header{source};
      binary_writer modified;
      modified.integer<int32_t>(header.integer<int32_t>());
      modified.integer<int32_t>(header.integer<int32_t>());
      header.integer<int32_t>();
      modified.integer<int32_t>(shift);
      modified.integer<int32_t>(header.integer<int32_t>());
      auto const bytes{modified.take()};
      random_state random;
      terrain ground{bytes, read_bitmaps(resources.read("dba/zone123.dba")).at(0), materials.materials, random};
      ground.paint_pad({750000, 750000}, formations.at(formation), materials.materials);
      ground.mark_footprint({760000, 740000}, 8500);
      ground.mark_footprint({735001, 757001}, 2600);
      if(crc32(ground.footprint_marks()) != marks) throw std::runtime_error{"formation marks differ"};
      ground.flatten();
      if(crc32(packed(ground)) != expected) throw std::runtime_error{"flattened terrain differs"};
    }
    file.require_end();
    std::cout << zones << " terrain grids, " << queries << " native heights, " << pads << " pads and flattened grids match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

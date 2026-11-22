#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "render/environment.h"
#include "resources/binary_writer.h"
#include "resources/resource_store.h"

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::binary_writer;
  using earthsiege2::crc32;
  using earthsiege2::draw_sky;
  using earthsiege2::fog_slice;
  using earthsiege2::framebuffer;
  using earthsiege2::palette_ranges;
  using earthsiege2::read_file;
  using earthsiege2::read_palette;
  using earthsiege2::read_world_settings;
  using earthsiege2::resource_store;
  using earthsiege2::sky_view;
  using earthsiege2::world_settings;
  try {
    if(argc != 3) throw std::runtime_error{"expected resources and environment fixtures"};
    resource_store resources{argv[1]};
    auto const data{read_file(argv[2])};
    binary_reader file{data};
    auto const cases{file.integer<uint32_t>()};
    std::vector<world_settings> worlds;
    for(int i{0}; i < 10; ++i) worlds.push_back(read_world_settings(resources.read("wld/world" + std::to_string(i) + ".wld")));
    for(unsigned int i{0}; i < cases; ++i) {
      auto const width{file.integer<int32_t>()};
      auto const height{file.integer<int32_t>()};
      sky_view view;
      view.scale = file.integer<int32_t>();
      auto const world{file.integer<int32_t>()};
      view.projection_shift = 8 + view.scale;
      view.pitch = file.integer<int32_t>();
      view.roll = file.integer<int32_t>();
      for(auto &v : view.centre) v = file.integer<int32_t>();
      for(auto &v : view.origin) v = file.integer<int32_t>();
      view.bounds.left = file.integer<int32_t>();
      view.bounds.top = file.integer<int32_t>();
      view.bounds.right = file.integer<int32_t>();
      view.bounds.bottom = file.integer<int32_t>();
      auto const expected{file.integer<uint32_t>()};
      framebuffer target{width, height};
      draw_sky(target, worlds.at(world), view);
      if(crc32(target.pixels()) != expected) {
        target.save("sky-failed.ppm", read_palette(resources.read("dpl/world" + std::to_string(world) + ".dpl")));
        throw std::runtime_error{"sky frame " + std::to_string(i) + " differs"};
      }
    }
    auto const range_count{file.integer<uint32_t>()};
    for(unsigned int i{0}; i < range_count; ++i) {
      auto const world{file.integer<uint32_t>()};
      auto const columns{file.integer<uint32_t>()};
      auto const rows{file.integer<uint32_t>()};
      auto const expected{file.integer<uint32_t>()};
      auto const ranges{palette_ranges(worlds.at(world))};
      if(ranges.size() != columns) throw std::runtime_error{"palette range columns differ"};
      binary_writer output;
      for(auto const &column : ranges) {
        if(column.size() != rows) throw std::runtime_error{"palette range rows differ"};
        for(auto const &pair : column) {
          for(auto v : pair) output.integer<int16_t>(v);
        }
      }
      if(crc32(output.take()) != expected) throw std::runtime_error{"palette range contents differ"};
    }
    auto const fog_count{file.integer<uint32_t>()};
    for(unsigned int i{0}; i < fog_count; ++i) {
      auto const distance{file.integer<int32_t>()};
      auto const visibility{file.integer<int32_t>()};
      file.integer<int32_t>();
      auto const slices{file.integer<int32_t>()};
      file.integer<int32_t>();
      if(fog_slice(distance, visibility, slices) != file.integer<uint32_t>()) throw std::runtime_error{"fog slice differs"};
    }
    file.require_end();
    std::cout << cases << " original sky frames, " << range_count << " palette ranges and " << fog_count << " fog selections match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

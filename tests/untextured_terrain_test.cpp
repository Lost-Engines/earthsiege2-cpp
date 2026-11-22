#include <cstdlib>
#include <iostream>
#include "render/terrain_renderer.h"
#include "resources/resource_store.h"
using earthsiege2::binary_reader;
using earthsiege2::crc32;
using earthsiege2::draw_untextured_terrain;
using earthsiege2::framebuffer;
using earthsiege2::read_file;
using earthsiege2::read_palette;
using earthsiege2::resource_store;
using earthsiege2::terrain_command;
using earthsiege2::terrain_view;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"resources and fixture required"};
  }
  resource_store resources{argv[1]};
  auto data = read_file(argv[2]);
  binary_reader f{data};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2FLAT1") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word = [&]{ return f.integer<int32_t>(); };
  int count = word();
  for(int i = 0; i < count; ++i) {
    int world = word();
    terrain_view view;
    view.projection.perspective_shift = word();
    view.projection.near_distance = 1 << view.projection.perspective_shift;
    terrain_command command;
    command.shade = uint8_t(word());
    command.fog_bias = word();
    command.points.resize(word());
    for(auto &p : command.points) {
      for(auto &x : p) {
        x = word();
    }
      }
    auto expected = f.integer<uint32_t>();
    auto colours = read_palette(resources.read("dpl/world" + std::to_string(world) + ".dpl"));
    auto raw = resources.read("rmp/world" + std::to_string(world) + ".rmp");
    binary_reader r{raw};
    auto levels = r.integer<uint32_t>();
    r.integer<uint32_t>();
    auto remap = r.take(r.remaining());
    framebuffer frame{320, 240};
    frame.clear(123);
    draw_untextured_terrain(frame, command, view, colours, remap, levels);
    if(crc32(frame.pixels()) != expected) {
      throw std::runtime_error{"flat terrain case " + std::to_string(i)};
    }
  }
  f.require_end();
  std::cout << count << " original flat terrain rasters match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

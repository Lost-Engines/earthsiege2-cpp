#include <cstdlib>
#include <iostream>
#include "render/scene_textures.h"
#include "resources/world.h"
using earthsiege2::binary_reader;
using earthsiege2::crc32;
using earthsiege2::read_file;
using earthsiege2::read_world_settings;
using earthsiege2::resource_store;
using earthsiege2::scene_textures;

int main(int argc, char **argv) try {
  if(argc != 3) throw std::runtime_error{"expected game data and mission atlas fixture"};
  resource_store resources{argv[1]};
  auto data = read_file(argv[2]);
  binary_reader file{data};
  auto cases = file.integer<uint32_t>();
  size_t frames{0};
  size_t pages{0};
  for(unsigned i{0}; i < cases; ++i) {
    auto world = file.integer<uint32_t>();
    auto settings = read_world_settings(resources.read("wld/world" + std::to_string(world) + ".wld"));
    scene_textures textures{resources, settings.names[3]};
    auto count = file.integer<uint32_t>();
    for(unsigned j{0}; j < count; ++j) {
      binary_reader name{file.take(file.integer<uint32_t>())};
      auto key = name.cstring();
      auto bank = textures.get(key);
      if(file.integer<uint32_t>() != bank.descriptors.size()) file.fail(key + " frame count");
      for(auto const &d : bank.descriptors) {
        for(auto v : {d.left, d.top, d.right, d.bottom}) {
          if(file.integer<int32_t>() != v) file.fail(key + " placement");
        }
        if(file.integer<uint16_t>() != d.page) file.fail(key + " page");
        if((file.integer<uint16_t>() != 0) != d.transparent) file.fail(key + " transparency");
        ++frames;
      }
    }
    auto const &atlas{textures.pages()};
    if(file.integer<uint32_t>() != atlas.size()) file.fail("page count");
    for(size_t p{0}; p < atlas.size(); ++p) {
      if(file.integer<uint32_t>() != crc32(atlas.page(p))) file.fail("page pixels");
      ++pages;
    }
  }
  file.require_end();
  std::cout << cases << " original mission atlases, " << frames << " descriptors and " << pages << " pages match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

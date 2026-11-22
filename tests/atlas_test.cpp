#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "render/texture_atlas.h"
#include "resources/resource_store.h"

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::crc32;
  using earthsiege2::read_bitmaps;
  using earthsiege2::read_file;
  using earthsiege2::resource_store;
  using earthsiege2::texture_atlas;
  try {
    if(argc != 3) throw std::runtime_error{"expected resources and atlas fixtures"};
    resource_store resources{argv[1]};
    auto const data{read_file(argv[2])};
    binary_reader file{data};
    auto const count{file.integer<uint32_t>()};
    size_t frames{0};
    size_t pages{0};
    for(unsigned int i{0}; i < count; ++i) {
      texture_atlas atlas;
      auto const banks{file.integer<uint32_t>()};
      for(unsigned int b{0}; b < banks; ++b) {
        binary_reader name{file.take(file.integer<uint32_t>())};
        auto const key{name.cstring()};
        auto const descriptors{atlas.add(read_bitmaps(resources.read(key)))};
        if(file.integer<uint32_t>() != descriptors.size()) throw std::runtime_error{key + " atlas count differs"};
        for(auto const &d : descriptors) {
          std::array<int32_t, 4> const actual{d.left, d.top, d.right, d.bottom};
          for(auto v : actual) {
            if(v != file.integer<int32_t>()) throw std::runtime_error{key + " atlas placement differs"};
          }
          if(d.page != file.integer<uint16_t>()) throw std::runtime_error{key + " atlas page differs"};
          if(d.transparent != (file.integer<uint16_t>() != 0)) throw std::runtime_error{key + " transparency differs"};
          ++frames;
        }
      }
      if(file.integer<uint32_t>() != atlas.size()) throw std::runtime_error{"atlas page count differs"};
      for(size_t p{0}; p < atlas.size(); ++p) {
        if(file.integer<uint32_t>() != crc32(atlas.page(p))) throw std::runtime_error{"atlas " + std::to_string(i) + " page " + std::to_string(p) + " pixels differ"};
        ++pages;
      }
    }
    file.require_end();
    std::cout << count << " original atlas layouts, " << frames << " frames, " << pages << " pages match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

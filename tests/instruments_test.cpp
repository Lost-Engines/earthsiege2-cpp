#include <cstdlib>
#include <iostream>
#include "render/cockpit_instruments.h"
#include "render/ui_primitives.h"
using earthsiege2::binary_reader;
using earthsiege2::combat_kind;
using earthsiege2::crc32;
using earthsiege2::draw_ellipse;
using earthsiege2::draw_rotated_bitmap;
using earthsiege2::framebuffer;
using earthsiege2::read_bitmaps;
using earthsiege2::read_file;
using earthsiege2::resource_store;
using earthsiege2::scanner_state;
using earthsiege2::sensor_unit;
using earthsiege2::update_scanner;
void require(bool value, std::string const &what) {
  if(!value) {
    throw std::runtime_error{what};
  }
}
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected game data and native instruments fixture"};
    }
    resource_store resources{argv[1]};
    auto bytes = read_file(argv[2]);
    binary_reader r{bytes};
    auto magic = r.take(8);
    require(std::string(magic.begin(), magic.end()) == "ES2INST1", "bad fixture");
    auto raw = resources.read("dat/colors.dat");
    binary_reader colours{raw};
    std::array<int, 27> lut;
    for(auto &c : lut) {
      c = colours.integer<int16_t>();
    }
    auto count = r.integer<uint32_t>();
    for(unsigned c{0}; c < count; ++c) {
      scanner_state s;
      s.range_index = r.integer<int32_t>();
      s.metres = r.integer<int32_t>();
      int n = r.integer<int32_t>();
      int target = r.integer<int32_t>();
      std::vector<sensor_unit> objects(n);
      for(int i{0}; i < n; ++i) {
        auto &u{objects[i]};
        u.id = i;
        u.kind = combat_kind(r.integer<int32_t>());
        for(auto &v : u.position) {
          v = r.integer<int32_t>();
        }
        u.heading = r.integer<int32_t>();
        u.side = r.integer<int32_t>();
        u.radar = r.integer<int32_t>();
        u.destroyed = r.integer<int32_t>();
        u.immobile = r.integer<int32_t>();
        u.invulnerable = r.integer<int32_t>();
        u.waiting = r.integer<int32_t>();
        u.active = r.integer<int32_t>();
      }
      objects[0].target = target;
      update_scanner(s, objects[0], objects);
      int expected_target = r.integer<int32_t>();
      int metres = r.integer<int32_t>();
      int total = r.integer<int32_t>();
      require(s.target == expected_target && s.metres == metres && int(s.contacts.size()) == total,
              "scanner frame " + std::to_string(c));
      for(int i{0}; i < total; ++i) {
        int x = r.integer<int32_t>();
        int y = r.integer<int32_t>();
        int colour = r.integer<int32_t>();
        auto const &v{s.contacts[i]};
        require(v.x == x && v.y == y && lut.at(v.colour) == colour,
                "scanner point " + std::to_string(c) + "/" + std::to_string(i));
      }
    }
    framebuffer frame{192, 160};
    auto ellipses = r.integer<uint32_t>();
    for(unsigned i{0}; i < ellipses; ++i) {
      int x = r.integer<int32_t>(), y = r.integer<int32_t>(), a = r.integer<int32_t>(),
          b = r.integer<int32_t>(), filled = r.integer<int32_t>();
      auto expected = r.integer<uint32_t>();
      frame.clear(77);
      draw_ellipse(frame, {x, y}, a, b, 98, filled);
      require(crc32(frame.pixels()) == expected, "ellipse " + std::to_string(i));
    }
    auto wedge = read_bitmaps(resources.read("hba/mfd.hba")).at(15);
    auto turns = r.integer<uint32_t>();
    for(unsigned i{0}; i < turns; ++i) {
      int x = r.integer<int32_t>();
      int y = r.integer<int32_t>();
      int angle = r.integer<int32_t>();
      auto expected = r.integer<uint32_t>();
      frame.clear(77);
      draw_rotated_bitmap(frame, wedge, {x, y}, int16_t(angle));
      require(crc32(frame.pixels()) == expected, "rotated wedge " + std::to_string(i));
    }
    r.require_end();
    std::cout << count << " original scanner frames, " << ellipses << " ellipse rasters, " << turns
              << " rotated wedge rasters\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

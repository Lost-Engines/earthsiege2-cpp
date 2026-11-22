#include <cstdlib>
#include <iostream>
#include "render/damage_detail.h"
using earthsiege2::binary_reader;
using earthsiege2::damage_detail;
using earthsiege2::damage_detail_subject;
using earthsiege2::framebuffer;
using earthsiege2::read_file;
using earthsiege2::read_palette;
using earthsiege2::rectangle;
using earthsiege2::resource_store;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"game and fixture required"};
  }
  resource_store resources{argv[1]};
  damage_detail paint{resources};
  auto bytes = read_file(argv[2]);
  binary_reader r{bytes};
  r.take(8);
  auto integer{[&]{return r.integer<int32_t>();}};
  auto string{[&]{
    auto b = r.take(integer());
    return std::string(reinterpret_cast<char const *>(b.data()), b.size());
  }};
  int count = integer();
  for(int c{0}; c < count; ++c) {
    damage_detail_subject subject;
    subject.stem = string();
    subject.flyer = subject.stem == "razor";
    int category = integer();
    int slot = integer();
    auto rect{[&]{return rectangle{integer(), integer(), integer(), integer()};}};
    auto screen = rect();
    auto column = rect();
    for(auto &x : subject.readings) {
      x = int16_t(integer());
    }
    int mounts = integer();
    for(int i{0}; i < mounts; ++i) {
      int s = integer();
      int icon = integer();
      subject.mounts.push_back({uint8_t(s), icon, icon < 0 ? std::string{} : "WPN" + std::to_string(i)});
    }
    int runs = integer();
    std::vector<uint8_t> expected;
    for(int i{0}; i < runs; ++i) {
      int n = integer();
      auto v = r.integer<uint8_t>();
      expected.insert(expected.end(), n, v);
    }
    framebuffer f;
    f.clear(23);
    paint.draw(f, screen, column, category, subject.stem.empty() ? nullptr : &subject, slot,
               std::array{"YOU", "BRUTUS", "BUTCHER", "RIGGS", "TARGET"}[slot]);
    size_t errors{0};
    size_t first{0};
    for(size_t i{0}; i < expected.size(); ++i) {
      if(expected[i] != f.pixels()[i]) {
        if(!errors) {
          first = i;
        }
        ++errors;
      }
    }
    if(errors) {
      auto colours = read_palette(resources.read("dpl/world0.dpl"));
      f.save("hdd-actual.ppm", colours);
      std::ranges::copy(expected, f.pixels().begin());
      f.save("hdd-expected.ppm", colours);
      throw std::runtime_error{"case " + std::to_string(c) + " " + subject.stem + " category " +
                               std::to_string(category) + ": " + std::to_string(errors) +
                               " pixels differ, first " + std::to_string(first % 640) + "," +
                               std::to_string(first / 640)};
    }
  }
  r.require_end();
  std::cout << count << " original heads-down damage pages match pixel for pixel\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

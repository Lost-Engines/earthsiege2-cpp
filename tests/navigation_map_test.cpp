#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/navigation_map.h"
using earthsiege2::binary_reader;
using earthsiege2::bitmap;
using earthsiege2::build_navigation_map;
using earthsiege2::bytes;
using earthsiege2::draw_navigation_map;
using earthsiege2::framebuffer;
using earthsiege2::map_placement;
using earthsiege2::place_navigation_map;
using earthsiege2::read_file;
using earthsiege2::rectangle;
using earthsiege2::vec2;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"map fixture required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2MAP01") {
    throw std::runtime_error{"bad map fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  auto rect{[&]{return rectangle{word(), word(), word(), word()};}};
  auto point{[&]{return vec2<int32_t>{word(), word()};}};
  auto equal{[&](bytes actual, bytes expected, std::string const &label){
    auto mismatch = std::ranges::mismatch(actual, expected);
    if(mismatch.in1 != actual.end() || mismatch.in2 != expected.end()) {
      throw std::runtime_error{label + " mismatch at " + std::to_string(mismatch.in1 - actual.begin())};
    }
  }};
  int count = word();
  std::vector<bitmap> maps;
  std::vector<rectangle> bounds;
  for(int i{0}; i < count; ++i) {
    int w = word();
    int shift = word();
    auto b = rect();
    auto h = f.take(w * w);
    auto actual = build_navigation_map(w, shift, h, b);
    int width = word();
    int height = word();
    if(actual.width != unsigned(width) || actual.height != unsigned(height)) {
      throw std::runtime_error{"map size mismatch"};
    }
    equal(actual.pixels, f.take(width * height), "map " + std::to_string(i));
    maps.push_back(std::move(actual));
    bounds.push_back(b);
  }
  int placements = word();
  for(int i{0}; i < placements; ++i) {
    auto b = rect();
    auto p = point();
    int scale = word();
    int16_t heading = word();
    map_placement expected{point(), point()};
    auto actual = place_navigation_map(b, p, scale, heading, {97, 60});
    if(actual != expected) {
      std::cerr << i << " actual " << actual.corner[0] << "," << actual.corner[1] << " " << actual.extent[0]
                << "," << actual.extent[1] << " expected " << expected.corner[0] << "," << expected.corner[1]
                << " " << expected.extent[0] << "," << expected.extent[1] << '\n';
      throw std::runtime_error{"map placement mismatch"};
    }
  }
  int frames = word();
  framebuffer image{194, 120};
  for(int i{0}; i < frames; ++i) {
    int index = word();
    auto p = point();
    int scale = word();
    int16_t heading = word();
    image.clear(123);
    draw_navigation_map(image, maps.at(index), bounds.at(index), p, scale, heading, {97, 60});
    equal(image.pixels(), f.take(194 * 120), "frame " + std::to_string(i));
  }
  f.require_end();
  std::cout << count << " native map rasters, " << placements << " placements, " << frames
            << " rotated frames match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

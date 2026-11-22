#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/cockpit_renderer.h"
using earthsiege2::binary_reader;
using earthsiege2::cockpit_renderer;
using earthsiege2::crc32;
using earthsiege2::draw_energy_meter;
using earthsiege2::framebuffer;
using earthsiege2::heading_position;
using earthsiege2::read_file;
using earthsiege2::read_palette;
using earthsiege2::rectangle;
using earthsiege2::resource_store;
using earthsiege2::shield_colours;
using earthsiege2::throttle_bottom;
namespace {
void require(bool v, std::string const &message) {
  if(!v) {
    throw std::runtime_error{message};
  }
}
auto rect(binary_reader &r)->rectangle {
  return {r.integer<int32_t>(), r.integer<int32_t>(), r.integer<int32_t>(), r.integer<int32_t>()};
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected game resources and gauge fixture"};
    }
    auto data = read_file(argv[2]);
    binary_reader r{data, "native cockpit captures"};
    auto magic = r.take(8);
    require(std::string(magic.begin(), magic.end()) == "ES2GAUG1", "bad fixture");
    auto meters = r.integer<uint32_t>();
    for(unsigned i{0}; i < meters; ++i) {
      auto w = r.integer<int32_t>();
      auto h = r.integer<int32_t>();
      auto area = rect(r);
      auto v = r.integer<int32_t>();
      auto repaint = r.integer<int32_t>();
      auto position = r.integer<int32_t>();
      auto crc = r.integer<uint32_t>();
      framebuffer frame(w, h);
      frame.clear(77);
      int actual = draw_energy_meter(frame, area, v, 1024, repaint);
      require(repaint || actual == position, "energy endpoint " + std::to_string(i));
      require(crc32(frame.pixels()) == crc, "energy framebuffer " + std::to_string(i));
    }
    auto levers = r.integer<uint32_t>();
    for(unsigned i{0}; i < levers; ++i) {
      auto area = rect(r);
      auto height = r.integer<int32_t>();
      auto value = r.integer<int32_t>();
      auto bottom = r.integer<int32_t>();
      require(throttle_bottom(area, height, value) == bottom, "throttle " + std::to_string(i));
    }
    auto shields = r.integer<uint32_t>();
    for(unsigned i{0}; i < shields; ++i) {
      auto front = r.integer<int32_t>();
      auto rear = r.integer<int32_t>();
      auto want = r.take(18);
      auto actual = shield_colours(front, rear);
      size_t at{0};
      for(auto c : actual) {
        for(auto v : c) {
          require(v == want[at++], "shield palette " + std::to_string(i));
        }
      }
    }
    auto compasses = r.integer<uint32_t>();
    for(unsigned i{0}; i < compasses; ++i) {
      auto angle = r.integer<int32_t>();
      auto width = r.integer<int32_t>();
      auto left = r.integer<int32_t>();
      auto want = r.take(12);
      binary_reader e{want};
      auto actual = heading_position(int16_t(angle), width, left);
      require(actual.first == e.integer<int32_t>() && actual.second == e.integer<int32_t>() &&
                  actual.x == e.integer<int32_t>(),
              "compass " + std::to_string(i));
    }
    r.require_end();
    resource_store resources{argv[1]};
    auto world = read_palette(resources.read("dpl/world0.dpl"));
    for(int scheme{0}; scheme < 9; ++scheme) {
      cockpit_renderer cockpit{resources, scheme};
      framebuffer frame;
      frame.clear(255);
      auto colours = cockpit.draw(frame, world, {500, 800, 400, 500, 32767, 8192});
      require(std::ranges::count(frame.pixels(), 255) > 20000,
              "canopy covered view aperture for scheme " + std::to_string(scheme));
      require(crc32(frame.pixels()) != 0, "empty cockpit frame");
      require(colours.colours[0] == world.colours[0], "cockpit changed non-cockpit palette entry");
    }
    std::cout << meters << " original LED frames, " << levers << " throttle positions, " << shields
              << " shield palettes, " << compasses << " compass positions; all nine cockpits loaded\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

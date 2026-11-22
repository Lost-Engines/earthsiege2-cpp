#include <cstdlib>
#include <iostream>
#include "render/cockpit_motion.h"
#include "render/cockpit_renderer.h"
using earthsiege2::binary_reader;
using earthsiege2::cockpit_motion;
using earthsiege2::cockpit_palette;
using earthsiege2::crc32;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::resource_store;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"expected resources and original fixture"};
  }
  resource_store resources{argv[1]};
  auto bytes = read_file(argv[2]);
  binary_reader f{bytes};
  auto magic = f.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2FRM01") {
    f.fail("magic");
  }
  auto histories = f.integer<uint32_t>();
  auto steps = f.integer<uint32_t>();
  for(unsigned h{0}; h < histories; ++h) {
    random_state random{int16_t(f.integer<uint32_t>())};
    cockpit_motion m;
    m.mode = f.integer<uint32_t>();
    for(unsigned t{0}; t < steps; ++t) {
      auto now = f.integer<uint32_t>();
      auto trigger = f.integer<uint32_t>();
      if(trigger & 1) {
        m.hit(now, random);
      }
      if(trigger & 2) {
        m.step(now);
      }
      int previous = m.total;
      m.hit_tick(now, random);
      m.step_tick(now);
      std::array got{-190 + m.projection_kick,
                     m.window_y,
                     m.widget_y,
                     320,
                     190 - m.projection_kick - previous,
                     0,
                     0,
                     639 - m.total,
                     479 - m.total};
      for(auto v : got) {
        if(v != f.integer<int32_t>()) {
          f.fail("frame " + std::to_string(h) + "/" + std::to_string(t));
        }
      }
    }
    auto const &r{random.snapshot()};
    for(auto v : r.words) {
      if(v != f.integer<uint16_t>()) {
        f.fail("frame RNG table");
      }
    }
    if(r.first != f.integer<uint8_t>() || r.second != f.integer<uint8_t>()) {
      f.fail("frame RNG cursors");
    }
  }
  auto palettes = f.integer<uint32_t>();
  auto operations = f.integer<uint32_t>();
  for(unsigned p{0}; p < palettes; ++p) {
    int world = f.integer<uint32_t>();
    int scheme = f.integer<uint32_t>();
    cockpit_palette colours{resources, world, scheme};
    for(unsigned t{0}; t < operations; ++t) {
      bool impact = f.integer<uint32_t>();
      std::array shields{f.integer<int32_t>(), f.integer<int32_t>()};
      int balance = f.integer<int32_t>();
      bool repaint = f.integer<uint32_t>();
      colours.update(impact, shields, balance, repaint);
      for(bool active : {false, true}) {
        std::vector<uint8_t> bytes;
        for(auto rgb : colours.colours(active).dac_colours) {
          bytes.insert(bytes.end(), rgb.begin(), rgb.end());
        }
        if(crc32(bytes) != f.integer<uint32_t>()) {
          f.fail("palette " + std::to_string(world) + "/" + std::to_string(scheme) + " step " +
                 std::to_string(t));
        }
      }
    }
  }
  f.require_end();
  std::cout << histories * steps << " original frame/projection states, " << palettes * operations
            << " paired persistent palettes match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

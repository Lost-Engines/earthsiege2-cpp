#include <cstdlib>
#include <iostream>
#include "render/cockpit_motion.h"
#include "resources/binary_reader.h"
using earthsiege2::binary_reader;
using earthsiege2::cockpit_motion;
using earthsiege2::random_state;
using earthsiege2::read_file;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"expected native fixture"};
  }
  auto bytes = read_file(argv[1]);
  binary_reader f{bytes};
  auto magic = f.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2SHA01") {
    f.fail("fixture magic");
  }
  auto histories = f.integer<uint32_t>();
  auto steps = f.integer<uint32_t>();
  for(unsigned h{0}; h < histories; ++h) {
    cockpit_motion m;
    m.shift = f.integer<uint32_t>();
    auto advance = f.integer<uint32_t>();
    random_state random{int16_t(advance)};
    for(unsigned t{0}; t < steps; ++t) {
      auto action = f.integer<uint32_t>();
      auto now = f.integer<uint32_t>();
      m.mode = f.integer<uint32_t>();
      m.transitioning = f.integer<uint32_t>();
      auto amount = f.integer<uint32_t>();
      switch(action) {
      case 0:
        m.hit(now, random);
        break;
      case 1:
        m.hit_tick(now, random);
        break;
      case 2:
        m.step(now);
        break;
      case 3:
        m.step_tick(now);
        break;
      case 4:
        m.set_band(amount);
        break;
      case 5:
        m.shake(amount);
        break;
      case 6:
        m.clear_shake();
        break;
      case 7:
        m.clear_kick();
        break;
      }
      std::array<int64_t, 24> got{m.hit_end,
                                  m.next_toggle,
                                  m.step_start,
                                  m.step_end,
                                  m.kick,
                                  0,
                                  0,
                                  0,
                                  m.band_y,
                                  m.low,
                                  m.high,
                                  m.total,
                                  m.armed,
                                  m.impact,
                                  m.saved_palette,
                                  m.original_palette,
                                  m.palette_flag,
                                  0,
                                  m.window_y,
                                  m.widget_y,
                                  640 + m.widget_y,
                                  480 + m.widget_y,
                                  320,
                                  240 + m.projection_kick};
      for(size_t i{0}; i < got.size(); ++i) {
        auto wanted = f.integer<uint32_t>();
        if(uint32_t(got[i]) != wanted) {
          throw std::runtime_error{"history " + std::to_string(h) + " step " + std::to_string(t) + " field " +
                                   std::to_string(i) + " got " + std::to_string(got[i]) + " expected " +
                                   std::to_string(int32_t(wanted))};
        }
      }
    }
    auto const &r{random.snapshot()};
    for(auto v : r.words) {
      if(v != f.integer<uint16_t>()) {
        f.fail("presentation RNG table");
      }
    }
    if(r.first != f.integer<uint8_t>() || r.second != f.integer<uint8_t>()) {
      f.fail("presentation RNG cursors");
    }
  }
  f.require_end();
  std::cout << histories * steps << " original cockpit motion states and complete RNG histories match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

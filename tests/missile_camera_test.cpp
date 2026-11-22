#include <cstdlib>
#include <iostream>
#include "render/missile_camera.h"
#include "resources/binary_reader.h"
using earthsiege2::binary_reader;
using earthsiege2::mfd_mode;
using earthsiege2::missile_camera_input;
using earthsiege2::missile_camera_state;
using earthsiege2::read_file;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"fixture required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2MIS01") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  int histories = word();
  int steps = word();
  for(int h{0}; h < histories; ++h) {
    mfd_mode m;
    m.selected = word();
    for(int s{0}; s < steps; ++s) {
      int manual = word();
      bool eo = word();
      if(manual >= 0) {
        m.select(manual);
      }
      m.synchronize(eo);
      std::array actual{m.selected, int(m.saved), int(m.holding), int(m.armed)};
      for(auto x : actual) {
        if(x != word()) {
          throw std::runtime_error{"mode history " + std::to_string(h) + " step " + std::to_string(s)};
        }
      }
    }
  }
  int paints = word();
  for(int i{0}; i < paints; ++i) {
    missile_camera_input in;
    missile_camera_state s;
    in.now = word();
    s.previous_strike = word();
    s.flash_phase = word();
    s.deadline = word();
    in.tracked = word();
    in.live = word();
    in.strike = word();
    in.ammunition = word();
    in.locked = word();
    for(auto &x : in.position) {
      x = word();
    }
    for(auto &x : in.angles) {
      x = int16_t(word());
    }
    auto p = s.paint(in);
    std::array actual{int(p.kind),
                      p.background,
                      p.lock_font,
                      p.lock_background,
                      p.position[0],
                      p.position[1],
                      p.position[2],
                      int(p.angles[0]),
                      int(p.angles[1]),
                      int(p.angles[2]),
                      int(in.tracked),
                      int(in.strike),
                      int(s.previous_strike),
                      int(s.flash_phase),
                      int(s.deadline)};
    for(size_t k{0}; k < actual.size(); ++k) {
      int expected = word();
      if(actual[k] != expected) {
        throw std::runtime_error{"paint " + std::to_string(i) + " field " + std::to_string(k) + ": " +
                                 std::to_string(actual[k]) + " != " + std::to_string(expected)};
      }
    }
  }
  int updates = word();
  for(int i{0}; i < updates; ++i) {
    bool tracked = word();
    bool enabled = word();
    bool locked = word();
    missile_camera_state s;
    s.dirty = uint8_t(word());
    int expected_dirty = word();
    int expected_event = word();
    int event = s.update(tracked, enabled, locked);
    if(s.dirty != expected_dirty || event != expected_event) {
      throw std::runtime_error{"dirty update"};
    }
  }
  f.require_end();
  std::cout << histories * steps << " mode transitions, " << paints << " paints, " << updates
            << " updates match original\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

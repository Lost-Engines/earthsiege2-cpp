#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/mfd_status.h"
#include "simulation/damage.h"
using earthsiege2::attributed_string;
using earthsiege2::binary_reader;
using earthsiege2::component_health;
using earthsiege2::framebuffer;
using earthsiege2::paint_status;
using earthsiege2::paper_doll;
using earthsiege2::read_damage_table;
using earthsiege2::read_file;
using earthsiege2::read_paper_doll;
using earthsiege2::recolour_diagram;
using earthsiege2::rectangle;
using earthsiege2::status_art;
using earthsiege2::status_font;
using earthsiege2::status_latch;
using earthsiege2::status_page;
using earthsiege2::status_region_damage;
using earthsiege2::status_subject;
using earthsiege2::vec2;
using earthsiege2::vec3;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"MFD fixture required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto m = f.take(8);
  if(std::string(m.begin(), m.end()) != "ES2MFDS1") {
    throw std::runtime_error{"bad MFD fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  auto text{[&]{
    auto b = f.take(word());
    return std::string(b.begin(), b.end());
  }};
  auto read{[&](auto &v){
    for(auto &x : v) {
      x = word();
    }
  }};
  int n = word();
  std::vector<paper_doll> dolls;
  for(int i{0}; i < n; ++i) {
    text();
    auto b = f.take(word());
    dolls.push_back(read_paper_doll(b));
  }
  std::array<std::vector<vec2<int>>, 4> sizes;
  for(int bank{1}; bank <= 3; ++bank) {
    sizes[bank].resize(word());
    for(auto &v : sizes[bank]) {
      read(v);
    }
  }
  std::vector<std::vector<attributed_string>> strings(29);
  for(int group : {17, 20, 21, 23, 24, 26, 27, 28}) {
    strings[group].resize(word());
    for(auto &s : strings[group]) {
      s.text = text();
    }
  }
  std::array<uint8_t, 27> colours;
  read(colours);
  int paints = word();
  for(int i{0}; i < paints; ++i) {
    auto const &d{dolls.at(word())};
    status_subject s;
    s.present = word();
    s.kind = word();
    s.own = word();
    s.squadmate = word() >= 0;
    s.side = word();
    s.destroyed = word();
    s.immobile = word();
    s.shields_down = word();
    s.flyer = word();
    s.damage = word();
    int font = word();
    bool scrambled = word();
    s.silhouette = word();
    read(s.position);
    vec3<int32_t> viewer;
    read(viewer);
    rectangle rect{word(), word(), word(), word()};
    read(s.readouts);
    s.name = s.kind == 2 ? "TEST FLYER" : s.squadmate ? "SQUAD PILOT" : "TEST HERC";
    status_art art{&d.views.at(2), {}};
    if(s.kind == 1 || s.kind == 2 || s.kind == 3) {
      art.silhouette_size = sizes[s.kind == 2 ? 3 : s.kind == 3 ? 2 : 1].at(s.kind == 2 ? 0 : s.silhouette);
    }
    status_page p;
    for(auto &l : p.labels) {
      l.text = "BEFORE";
    }
    p.labels[1].face = status_font(font);
    paint_status(p, s, art, viewer, rect, scrambled, colours, strings);
    std::vector<std::vector<int32_t>> actual;
    std::vector<std::vector<int32_t>> expected;
    for(auto const &c : p.drawing) {
      if(c.kind == 0) {
        actual.push_back({0, c.mode, c.colour, c.area.left, c.area.top, c.area.right, c.area.bottom});
      }
      if(c.kind == 1) {
        actual.push_back({1, c.bank, c.image, c.area.left, c.area.top});
      }
      if(c.kind == 2) {
        actual.push_back({2, c.area.left, c.area.top, c.area.right, c.area.bottom, c.key, c.colour, c.mode});
      }
    }
    int commands = word();
    for(int j{0}; j < commands; ++j) {
      std::vector<int32_t> row(word());
      read(row);
      expected.push_back(row);
    }
    if(actual != expected) {
      std::cerr << "drawing case " << i << " kind " << s.kind << '\n';
      for(auto const &v : actual) {
        for(auto x : v) {
          std::cerr << x << ' ';
        }
        std::cerr << '\n';
      }
      std::cerr << "expected\n";
      for(auto const &v : expected) {
        for(auto x : v) {
          std::cerr << x << ' ';
        }
        std::cerr << '\n';
      }
      throw std::runtime_error{"MFD drawing mismatch"};
    }
    int averages = word();
    for(int j{0}; j < averages; ++j) {
      int region = word();
      int value = word();
      if(status_region_damage(region, s.flyer, s.readouts) != value) {
        throw std::runtime_error{"region average mismatch"};
      }
    }
    for(int j{0}; j < 5; ++j) {
      int face = word();
      auto value = text();
      if(int(p.labels[j].face) != face || p.labels[j].text != value) {
        std::cerr << "case " << i << " label " << j << " got " << int(p.labels[j].face) << " ["
                  << p.labels[j].text << "] expected " << face << " [" << value << "]\n";
        throw std::runtime_error{"MFD label mismatch"};
      }
    }
  }
  int steps = word();
  status_latch latch;
  for(int i{0}; i < steps; ++i) {
    bool present = word();
    bool destroyed = word();
    bool immobile = word();
    uint32_t now = word();
    bool retained = word();
    bool armed = word();
    uint32_t deadline = word();
    latch.retain(present ? 0 : -1, destroyed || immobile, now);
    if((latch.subject >= 0) != retained || latch.hold_armed != armed || latch.hold_deadline != deadline) {
      throw std::runtime_error{"MFD hold mismatch " + std::to_string(i)};
    }
  }
  int arrays = word();
  for(int i{0}; i < arrays; ++i) {
    auto table = read_damage_table(f.take(word()));
    component_health h{table};
    std::vector<int16_t> main(word());
    read(main);
    std::vector<int16_t> internals(word());
    read(internals);
    h.main = main;
    h.internals = internals;
    std::array<int16_t, 42> expected;
    read(expected);
    if(h.readouts(table) != expected) {
      throw std::runtime_error{"readout mismatch " + std::to_string(i)};
    }
  }
  int scrambles = word();
  for(int i{0}; i < scrambles; ++i) {
    status_latch state;
    state.scramble_requested = word();
    state.scrambled = word();
    state.scramble_deadline = uint32_t(word());
    uint32_t now = word();
    bool active = word();
    uint32_t deadline = word();
    state.update_scramble(now);
    if(state.scrambled != active || state.scramble_deadline != deadline || state.scramble_requested) {
      throw std::runtime_error{"scramble mismatch"};
    }
  }
  int walks = word();
  for(int i{0}; i < walks; ++i) {
    int width = word();
    int height = word();
    rectangle r{word(), word(), word(), word()};
    int key = word();
    int tint = word();
    int mode = word();
    auto pixels = f.take(width * height);
    auto expected = f.take(width * height);
    framebuffer frame{width, height};
    std::ranges::copy(pixels, frame.pixels().begin());
    recolour_diagram(frame, r, key, tint, mode, colours[19]);
    if(!std::ranges::equal(frame.pixels(), expected)) {
      throw std::runtime_error{"diagram pixel walk mismatch " + std::to_string(i)};
    }
  }
  f.require_end();
  std::cout << paints << " original MFD paints, " << steps << " retention steps and " << arrays
            << " damage arrays match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

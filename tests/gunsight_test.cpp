#include <cstdlib>
#include <iostream>
#include "render/gunsight.h"
using earthsiege2::binary_reader;
using earthsiege2::display_speed;
using earthsiege2::hud_clock;
using earthsiege2::make_waypoint_indicator;
using earthsiege2::nav_marker;
using earthsiege2::read_file;
using earthsiege2::rectangle;
using earthsiege2::vec3;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"gunsight fixture required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2GUNS1") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  auto read{[&](auto &v){
    for(auto &x : v) {
      x = word();
    }
  }};
  int count = word();
  for(int i{0}; i < count; ++i) {
    vec3<int32_t> pos;
    vec3<int32_t> point;
    read(pos);
    read(point);
    int16_t heading = word();
    rectangle r{word(), word(), word(), word()};
    int shift = word();
    bool marker = word();
    bool present = word();
    int cursor = word();
    std::vector<std::vector<int32_t>> expected;
    std::vector<std::vector<int32_t>> actual;
    int rows = word();
    for(int j{0}; j < rows; ++j) {
      std::vector<int32_t> row(word());
      read(row);
      expected.push_back(row);
    }
    auto label = f.take(word());
    std::string text(label.begin(), label.end());
    std::string caption;
    if(present) {
      auto w = make_waypoint_indicator(pos, point, heading, r, shift, marker, cursor);
      std::vector<int32_t> row{1, w.colour, 1};
      for(auto p : w.points) {
        row.insert(row.end(), p.begin(), p.end());
      }
      actual.push_back(row);
      caption = w.caption;
    }
    if(actual != expected || caption != text) {
      std::cerr << "waypoint " << i << " actual " << caption << " expected " << text << '\n';
      throw std::runtime_error{"waypoint mismatch"};
    }
  }
  int clocks = word();
  for(int i{0}; i < clocks; ++i) {
    hud_clock c;
    c.seconds = word();
    c.deadline = uint32_t(word());
    uint32_t now = word();
    uint32_t deadline = word();
    auto t = f.take(5);
    std::string expected(t.begin(), t.end());
    c.tick(now);
    if(c.text() != expected || c.deadline != deadline) {
      throw std::runtime_error{"clock mismatch " + std::to_string(i)};
    }
  }
  int speeds = word();
  for(int i{0}; i < speeds; ++i) {
    bool flyer = word();
    int speed = word();
    int shown = word();
    int max = word();
    int expected = word();
    int actual = display_speed(flyer, speed, shown, max);
    if(actual != expected) {
      std::cerr << i << " speed " << actual << " expected " << expected << '\n';
      throw std::runtime_error{"speed mismatch"};
    }
  }
  int markers = word();
  for(int i{0}; i < markers; ++i) {
    vec3<int32_t> pos;
    vec3<int32_t> point;
    read(pos);
    read(point);
    nav_marker marker{point, bool(word()), bool(word())};
    bool present = word();
    bool armed = word();
    int message = word();
    bool posted = marker.tick(pos);
    if(marker.present != present || marker.armed != armed || (posted ? 29 : -1) != message) {
      throw std::runtime_error{"marker mismatch " + std::to_string(i)};
    }
  }
  f.require_end();
  std::cout << count << " waypoint frames, " << clocks << " clock updates and " << speeds
            << " speed readouts match original code\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

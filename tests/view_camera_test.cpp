#include <cstdlib>
#include <iostream>
#include "resources/binary_reader.h"
#include "simulation/view_camera.h"
using earthsiege2::binary_reader;
using earthsiege2::camera_pose;
using earthsiege2::camera_trail;
using earthsiege2::read_file;
using earthsiege2::vec3;
using earthsiege2::view_camera;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"fixture required"};
  }
  auto raw = read_file(argv[1]);
  binary_reader f{raw};
  auto m = f.take(8);
  if(std::string(m.begin(), m.end()) != "ES2CAM01") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  auto read{[&](auto &v){
    for(auto &x : v) {
      x = word();
    }
  }};
  int histories = word();
  int steps = word();
  for(int i{0}; i < histories; ++i) {
    view_camera c;
    c.mode = word();
    read(c.position);
    read(c.angles);
    c.distance = word();
    c.speed = word();
    read(c.orbit);
    read(c.rates);
    read(c.centre);
    read(c.eye);
    c.locked = word();
    camera_trail trail;
    trail.prime(c);
    for(int j{0}; j < steps; ++j) {
      int16_t steer = word();
      int16_t throttle = word();
      bool trigger = word();
      camera_pose subject;
      read(subject.position);
      read(subject.angles);
      int16_t delta = word();
      int floor = word();
      vec3<int16_t> normal;
      read(normal);
      std::vector<std::array<int, 3>> queries;
      std::vector<std::array<int, 3>> expected_queries;
      c.steer(steer, throttle, trigger);
      trail.record(subject, delta);
      c.update(
          subject, trail,
          [&](auto p){
            queries.push_back({0, p[0], p[1]});
            return floor;
          },
          [&](auto p)->std::optional<vec3<int16_t>> {
            queries.push_back({1, p[0], p[1]});
            return normal;
          });
      std::vector<int> actual;
      for(auto x : c.position) {
        actual.push_back(x);
      }
      for(auto x : c.angles) {
        actual.push_back(x);
      }
      actual.push_back(c.distance);
      actual.push_back(c.speed);
      for(auto x : c.orbit) {
        actual.push_back(x);
      }
      for(auto x : c.rates) {
        actual.push_back(x);
      }
      actual.push_back(trail.cursor);
      for(size_t k{0}; k < actual.size(); ++k) {
        int expected = word();
        if(actual[k] != expected) {
          throw std::runtime_error{"history " + std::to_string(i) + " step " + std::to_string(j) + " field " +
                                   std::to_string(k) + ": " + std::to_string(actual[k]) +
                                   " != " + std::to_string(expected)};
        }
      }
      int count = word();
      for(int k{0}; k < count; ++k) {
        expected_queries.push_back({word(), word(), word()});
      }
      if(queries != expected_queries) {
        throw std::runtime_error{"terrain query mismatch"};
      }
    }
  }
  f.require_end();
  std::cout << histories * steps
            << " original free/orbit/chase camera updates match both retail executables\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

#include <cstdlib>
#include <iostream>
#include "simulation/navigation.h"
using earthsiege2::binary_reader;
using earthsiege2::follow_route;
using earthsiege2::navigate;
using earthsiege2::navigation_unit;
using earthsiege2::read_file;
using earthsiege2::steer_formation;
using earthsiege2::steer_to_point;
using earthsiege2::steering_command;
using earthsiege2::vec3;
namespace {
auto unit(binary_reader &f)->navigation_unit {
  navigation_unit a;
  for(auto *v : {&a.position, &a.destination}) {
    for(auto &x : *v) {
      x = f.integer<int32_t>();
    }
  }
  for(auto *v : {&a.heading, &a.speed, &a.cruise, &a.standing, &a.pitch, &a.roll}) {
    *v = f.integer<int16_t>();
  }
  a.turbo_charge = f.integer<int32_t>();
  for(auto *v : {&a.turbo_active, &a.radar_setting, &a.scan_order, &a.player, &a.radar}) {
    *v = f.integer<uint8_t>();
  }
  return a;
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original navigation fixture"};
    }
    auto raw = read_file(argv[1]);
    binary_reader f{raw, "navigation"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2NAV02") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    for(uint32_t i{0}; i < count; ++i) {
      auto kind = f.integer<uint8_t>();
      auto leader = unit(f);
      auto follower = unit(f);
      vec3<int32_t> point{};
      vec3<int32_t> offset{};
      for(auto *v : {&point, &offset}) {
        for(auto &x : *v) {
          x = f.integer<int32_t>();
        }
      }
      auto cursor = f.integer<int16_t>();
      bool closed = f.integer<uint8_t>();
      auto observer = f.integer<uint8_t>();
      std::vector<vec3<int32_t>> points(f.integer<uint16_t>());
      for(auto &p : points) {
        for(auto &x : p) {
          x = f.integer<int32_t>();
        }
      }
      auto &self{observer ? follower : leader};
      bool arrived{false};
      steering_command actual;
      if(kind == 0) {
        actual = steer_to_point(self, point, arrived);
      } else if(kind == 1) {
        actual = steer_formation(self, leader, offset);
      } else if(kind == 2) {
        actual = follow_route(self, points, cursor, closed);
      } else {
        actual = navigate(self, leader, !observer, offset, points, cursor, closed);
      }
      steering_command expected{f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>()};
      auto expected_cursor = f.integer<int16_t>();
      bool expected_arrived = f.integer<uint8_t>(), turbo = f.integer<uint8_t>(),
           radar = f.integer<uint8_t>();
      if(actual != expected || cursor != expected_cursor || (kind == 0 && arrived != expected_arrived) ||
         self.turbo_active != turbo || self.radar != radar) {
        f.fail("case " + std::to_string(i) + " kind " + std::to_string(kind) + " command " +
               std::to_string(actual.turn) + "," + std::to_string(actual.speed) + " expected " +
               std::to_string(expected.turn) + "," + std::to_string(expected.speed));
      }
      auto torso = f.integer<uint8_t>();
      if(torso != (kind == 3 ? 1 : 0)) {
        f.fail("native torso-centering boundary");
      }
      for(int j{0}; j < torso; ++j) {
        auto id = f.integer<int16_t>();
        auto range = f.integer<int32_t>();
        if(id != observer || range != 0) {
          f.fail("native torso call");
        }
      }
    }
    f.require_end();
    std::cout << count << " original route, formation and navigation decisions match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

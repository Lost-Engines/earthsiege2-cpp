#include <cstdlib>
#include <iostream>
#include "simulation/avoidance.h"
#include "simulation/fixed_math.h"
using earthsiege2::avoid_obstacles;
using earthsiege2::avoidance_body;
using earthsiege2::avoidance_state;
using earthsiege2::avoidance_world;
using earthsiege2::binary_reader;
using earthsiege2::fixed_multiply;
using earthsiege2::read_file;
using earthsiege2::steering_command;
using earthsiege2::vec2;
using earthsiege2::vec3;
namespace {
struct world : avoidance_world {
  int32_t ground{0};
  size_t cursor{0};
  std::array<std::optional<int32_t>, 2> shapes{};
  std::array<std::optional<int32_t>, 2> fractions{};
  std::vector<std::pair<vec3<int32_t>, vec3<int32_t>>> calls;
  auto height(vec3<int32_t> const &)->int32_t override {
    return ground;
  }
  auto shape(vec3<int32_t> const &start, vec3<int32_t> const &end)->std::optional<int32_t> override {
    calls.emplace_back(start, end);
    return shapes.at(cursor);
  }
  auto terrain(vec3<int32_t> const &start, vec3<int32_t> const &end)
->std::optional<vec3<int32_t>> override {
    if(calls.back() != std::pair{start, end}) {
      throw std::runtime_error{"probe order"};
    }
    auto fraction = fractions.at(cursor++);
    if(!fraction) {
      return {};
    }
    vec3<int32_t> hit{};
    for(size_t k{0}; k < 3; ++k) {
      hit[k] = start[k] + fixed_multiply(end[k] - start[k], *fraction, 10);
    }
    return hit;
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original avoidance fixture"};
    }
    auto raw = read_file(argv[1]);
    binary_reader f{raw, "avoidance"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2AVD01") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    size_t probes{0};
    for(uint32_t i{0}; i < count; ++i) {
      avoidance_state a;
      world w;
      for(auto &x : a.position) {
        x = f.integer<int32_t>();
      }
      for(auto &x : a.angles) {
        x = f.integer<int16_t>();
      }
      for(auto *x : {&a.speed, &a.bias, &a.reverse_speed}) {
        *x = f.integer<int16_t>();
      }
      a.unstick = f.integer<int32_t>();
      a.backing = f.integer<uint8_t>();
      a.leader_player = f.integer<uint8_t>();
      w.ground = f.integer<int32_t>();
      std::vector<avoidance_body> others(f.integer<uint8_t>());
      for(auto &b : others) {
        b.id = f.integer<int16_t>();
        for(auto &x : b.position) {
          x = f.integer<int32_t>();
        }
        b.collision_radius = f.integer<int16_t>();
        b.pending = f.integer<uint8_t>();
      }
      for(size_t k{0}; k < 2; ++k) {
        for(auto *values : {&w.shapes, &w.fractions}) {
          if(f.integer<uint8_t>()) {
            (*values)[k] = f.integer<int32_t>();
          }
        }
      }
      std::vector<vec2<int32_t>> line(f.integer<uint8_t>());
      for(auto &p : line) {
        for(auto &x : p) {
          x = f.integer<int32_t>();
        }
      }
      steering_command c{f.integer<int16_t>(), f.integer<int16_t>(), 0};
      bool flags = f.integer<uint8_t>();
      avoid_obstacles(a, others, line, c, flags, w);
      auto turn = f.integer<int16_t>();
      auto speed = f.integer<int16_t>();
      auto n = f.integer<uint8_t>();
      if(c.turn != turn || c.speed != speed || w.calls.size() != n) {
        f.fail("case " + std::to_string(i) + " command/probe count " + std::to_string(c.turn) + "," +
               std::to_string(c.speed) + " != " + std::to_string(turn) + "," + std::to_string(speed));
      }
      for(size_t k{0}; k < n; ++k) {
        vec3<int32_t> start{};
        vec3<int32_t> end{};
        for(auto *p : {&start, &end}) {
          for(auto &x : *p) {
            x = f.integer<int32_t>();
          }
        }
        auto mode = f.integer<int32_t>();
        if(w.calls[k] != std::pair{start, end} || mode != 1) {
          f.fail("probe geometry");
        }
        ++probes;
      }
    }
    f.require_end();
    std::cout << count << " original obstacle decisions and " << probes << " probes match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

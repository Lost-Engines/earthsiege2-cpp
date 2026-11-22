#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <map>
#include "simulation/sensors.h"
#include "support/combat_fixture.h"
using earthsiege2::binary_reader;
using earthsiege2::combatant;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::sensor_unit;
using earthsiege2::sensor_world;
using earthsiege2::tick_sensors;
using earthsiege2::vec3;
namespace {
using ray = std::array<int32_t, 6>;
auto key(vec3<int32_t> const &a, vec3<int32_t> const &b)->ray {
  return {a[0], a[1], a[2], b[0], b[1], b[2]};
}
struct world : sensor_world {
  std::map<ray, bool> answers;
  std::vector<ray> rays;
  std::vector<int> actions;
  std::vector<std::pair<int, int>> sights;
  auto clear_ray(vec3<int32_t> const &a, vec3<int32_t> const &b)->bool override {
    auto r = key(a, b);
    rays.push_back(r);
    return answers.at(r);
  }
  void engage(int id) override {
    actions.push_back(id);
  }
  void sighted(int a, int b) override {
    sights.emplace_back(a, b);
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original sensor fixture"};
    }
    auto raw = read_file(argv[1]);
    binary_reader f{raw, "sensors"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2SNS01") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    size_t ticks{0};
    size_t rays{0};
    size_t actions{0};
    size_t sights{0};
    for(uint32_t i{0}; i < count; ++i) {
      random_state random{f.integer<int16_t>()};
      auto n = f.integer<uint16_t>();
      std::vector<sensor_unit> units(n);
      for(auto &a : units) {
        static_cast<combatant &>(a) = earthsiege2::fixture::combat_unit(f);
        for(auto *x : {&a.waiting, &a.active, &a.engaged, &a.action_held, &a.action}) {
          *x = f.integer<uint8_t>();
        }
        a.sight_height = f.integer<int32_t>();
        a.shared_sight_transform = f.integer<uint8_t>();
        a.omnidirectional = f.integer<uint8_t>();
        a.los_timer = f.integer<int16_t>();
        a.decay_timer = f.integer<int16_t>();
        auto data = f.take(n);
        a.los.assign(data.begin(), data.end());
      }
      world w;
      for(auto const &a : units) {
        for(auto const &b : units) {
          bool clear = f.integer<uint8_t>();
          if(a.id == b.id) {
            continue;
          }
          auto from = a.position;
          auto to = b.position;
          from[2] += a.shared_sight_transform && b.shared_sight_transform ? b.sight_height : a.sight_height;
          to[2] += b.sight_height;
          w.answers.emplace(key(from, to), clear);
        }
      }
      auto frames = f.integer<uint8_t>();
      for(size_t j{0}; j < frames; ++j) {
        auto delta = f.integer<int16_t>();
        w.rays.clear();
        w.sights.clear();
        w.actions.clear();
        tick_sensors(units, delta, random, w);
        auto label = "scene " + std::to_string(i) + " tick " + std::to_string(j);
        for(auto const &a : units) {
          bool radar = f.integer<uint8_t>();
          std::vector<int> contacts(f.integer<uint16_t>());
          for(auto &x : contacts) {
            x = f.integer<int16_t>();
          }
          auto actual = a.contacts;
          std::ranges::sort(actual);
          bool engaged = f.integer<uint8_t>();
          auto los = f.take(n);
          auto timer = f.integer<int16_t>();
          auto decay = f.integer<int16_t>();
          bool ecm = f.integer<uint8_t>();
          if(a.radar != radar || actual != contacts || a.engaged != engaged ||
             !std::ranges::equal(a.los, los) || a.los_timer != timer || a.decay_timer != decay ||
             a.action_held != ecm) {
            f.fail(label + " object " + std::to_string(a.id));
          }
        }
        auto events = f.integer<uint16_t>();
        if(events != w.actions.size()) {
          f.fail(label + " action count");
        }
        for(auto a : w.actions) {
          if(a != f.integer<int16_t>()) {
            f.fail(label + " action");
          }
        }
        actions += events;
        events = f.integer<uint16_t>();
        if(events != w.rays.size()) {
          f.fail(label + " ray count");
        }
        for(auto const &r : w.rays) {
          for(auto x : r) {
            if(x != f.integer<int32_t>()) {
              f.fail(label + " ray endpoint");
            }
          }
        }
        rays += events;
        events = f.integer<uint16_t>();
        if(events != w.sights.size()) {
          f.fail(label + " sight count");
        }
        for(auto [a, b] : w.sights) {
          auto aa = f.integer<int16_t>();
          auto bb = f.integer<int16_t>();
          if(a != aa || b != bb) {
            f.fail(label + " sight event");
          }
        }
        sights += events;
        earthsiege2::fixture::random_matches(f, random);
        ++ticks;
      }
    }
    f.require_end();
    std::cout << ticks << " original detection ticks, " << rays << " terrain rays, " << actions
              << " engagement actions and " << sights << " sighting calls match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

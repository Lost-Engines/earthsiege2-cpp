#include <cstdlib>
#include <iostream>
#include "resources/binary_reader.h"
#include "simulation/aircraft_motion.h"
using earthsiege2::aircraft_status;
using earthsiege2::aircraft_world;
using earthsiege2::binary_reader;
using earthsiege2::flight_state;
using earthsiege2::model_transform;
using earthsiege2::move_aircraft;
using earthsiege2::read_file;
using earthsiege2::vec3;
namespace {
struct world : aircraft_world {
  aircraft_status &status;
  std::array<int32_t, 6> depths{};
  std::array<bool, 5> rays{};
  std::array<bool, 29> kills{};
  size_t hi{0};
  size_t ri{0};
  std::vector<std::vector<int32_t>> events;
  explicit world(aircraft_status &s) : status{s} {}
  auto height(vec3<int32_t> const &p)->int32_t override {
    auto z = p[2] + depths[hi++ % depths.size()];
    events.push_back({0, p[0], p[1], p[2], z});
    return z;
  }
  auto ray(model_transform const &t, int32_t distance, int16_t radius)->bool override {
    bool hit = rays[ri++ % rays.size()];
    std::vector<int32_t> e{1};
    e.insert(e.end(), t.translation.begin(), t.translation.end());
    e.insert(e.end(), t.basis.begin(), t.basis.end());
    e.insert(e.end(), {t.type, distance, radius, int(hit)});
    events.push_back(e);
    return hit;
  }
  void damage(int16_t comp, vec3<int32_t> const &p, int16_t armour, int16_t shield) override {
    events.push_back({2, comp, p[0], p[1], p[2], armour, shield});
    if(kills.at(comp)) {
      status.health.at(comp) = 0;
    }
  }
  void debris(int16_t group, vec3<int32_t> const &p) override {
    events.push_back({3, group, p[0], p[1], p[2]});
  }
  void sound_start(int id) override {
    events.push_back({4, id});
  }
  void sound_stop(int id) override {
    events.push_back({5, id});
  }
  void sound_pitch(int id, uint16_t pitch) override {
    events.push_back({6, id, pitch});
  }
  void sound_position(int id, vec3<int32_t> const &p) override {
    events.push_back({7, id, p[0], p[1], p[2]});
  }
  void converge(int32_t distance) override {
    events.push_back({8, distance});
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original aircraft motion fixture"};
    }
    auto data = read_file(argv[1]);
    binary_reader f{data, "aircraft motion"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2AIR01") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    size_t events{0};
    for(uint32_t i{0}; i < count; ++i) {
      bool flyer = f.integer<uint8_t>();
      flight_state s;
      aircraft_status status;
      world w{status};
      for(auto &x : s.angles) {
        x = f.integer<int16_t>();
      }
      for(auto &x : s.position) {
        x = f.integer<int32_t>();
      }
      for(auto &x : s.body) {
        x = f.integer<int32_t>();
      }
      for(auto &x : s.world) {
        x = f.integer<int32_t>();
      }
      for(auto &x : s.rates) {
        x = f.integer<int16_t>();
      }
      status.health.resize(29);
      for(auto &x : status.health) {
        x = f.integer<int16_t>();
      }
      status.immobile = f.integer<uint8_t>();
      status.dead = f.integer<uint8_t>();
      status.player = f.integer<uint8_t>();
      status.heard = f.integer<uint8_t>();
      auto delta = f.integer<int16_t>();
      for(auto &x : w.depths) {
        x = f.integer<int32_t>();
      }
      for(auto &x : w.rays) {
        x = f.integer<uint8_t>();
      }
      for(auto j : {0, 4, 5, 6, 7, 8}) {
        w.kills[j] = f.integer<uint8_t>();
      }
      vec3<int32_t> camera;
      for(auto &x : camera) {
        x = f.integer<int32_t>();
      }
      std::optional<vec3<int32_t>> target;
      if(f.integer<uint8_t>()) {
        target.emplace();
        for(auto &x : *target) {
          x = f.integer<int32_t>();
        }
      }
      move_aircraft(s, status, delta, flyer, camera, target, w);
      auto check{[&]<typename T>(T value, std::string const &field){
        auto expected = f.integer<T>();
        if(value != expected) {
          f.fail("case " + std::to_string(i) + " " + field + ": " + std::to_string(value) +
                 " != " + std::to_string(expected));
        }
      }};
      for(auto x : s.position) {
        check(x, "position");
      }
      for(auto x : s.angles) {
        check(x, "angles");
      }
      for(auto x : s.rates) {
        check(x, "rates");
      }
      check(uint8_t(status.immobile), "immobile");
      check(uint8_t(status.heard), "heard");
      check(uint8_t(status.cached), "cached");
      for(auto x : status.health) {
        check(x, "health");
      }
      check(uint16_t(w.events.size()), "event count");
      for(size_t j{0}; j < w.events.size(); ++j) {
        std::vector<int32_t> expected(f.integer<uint8_t>());
        for(auto &x : expected) {
          x = f.integer<int32_t>();
        }
        if(expected != w.events[j]) {
          f.fail("case " + std::to_string(i) + " event " + std::to_string(j));
        }
        ++events;
      }
    }
    f.require_end();
    std::cout << count << " original aircraft movements and " << events << " ordered effects match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

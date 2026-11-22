#include <cstdlib>
#include <iostream>
#include "resources/binary_reader.h"
#include "simulation/drop_pod.h"
using earthsiege2::binary_reader;
using earthsiege2::drop_pod;
using earthsiege2::drop_pod_world;
using earthsiege2::launch_drop_pod;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::tick_drop_pod;
using earthsiege2::vec3;
namespace {
struct event {
  uint8_t kind;
  int16_t value;
  vec3<int32_t> point;
  auto operator==(event const &) const->bool = default;
};
struct world : drop_pod_world {
  int32_t floor{0};
  bool obstruction{false};
  bool released{false};
  vec3<int32_t> leader{123, 456, 789};
  std::vector<event> events;
  auto ground(vec3<int32_t> const &)->int32_t override {
    return floor;
  }
  void sound(int id, vec3<int32_t> const &p) override {
    events.push_back({0, int16_t(id), p});
  }
  auto blast(vec3<int32_t> const &p, int radius, int16_t damage)->bool override {
    if(damage != 10000) {
      throw std::runtime_error{"blast damage changed"};
    }
    events.push_back({1, int16_t(radius), p});
    return obstruction;
  }
  void release_group(int group, vec3<int32_t> const &p) override {
    if(group != 0) {
      throw std::runtime_error{"wrong released group"};
    }
    released = true;
    leader = p;
  }
  void mark_ground(int shape, vec3<int32_t> const &p) override {
    events.push_back({2, int16_t(shape), p});
  }
};
auto rng(binary_reader &r)->random_state::state {
  random_state::state s;
  for(auto &v : s.words) {
    v = r.integer<uint16_t>();
  }
  s.first = r.integer<uint8_t>();
  s.second = r.integer<uint8_t>();
  return s;
}
void snapshot(binary_reader &r, drop_pod const &p, world const &w, bool done, std::string const &label) {
  auto check{[&]<typename T>(T actual){
    auto expected = r.integer<T>();
    if(expected != actual) {
      throw std::runtime_error{label + " state at byte " + std::to_string(r.position()) + ": " +
                               std::to_string(actual) + " != " + std::to_string(expected)};
    }
  }};
  for(auto v : p.position) {
    check(v);
  }
  for(auto v : p.velocity) {
    check(v);
  }
  check(p.pitch);
  check(p.heading);
  check(uint8_t(p.landed));
  check(uint8_t(p.obstructed));
  check(p.progress);
  check(uint8_t(p.whistled));
  check(int16_t(p.frame));
  check(uint8_t(done));
  check(uint8_t(w.released));
  for(auto v : w.leader) {
    check(v);
  }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected native pod fixture"};
    }
    auto data = read_file(argv[1]);
    binary_reader r{data};
    r.take(8);
    auto count = r.integer<uint32_t>();
    size_t total{0};
    for(unsigned i{0}; i < count; ++i) {
      vec3<int32_t> target;
      for(auto &v : target) {
        v = r.integer<int32_t>();
      }
      world w;
      w.floor = r.integer<int32_t>();
      w.obstruction = r.integer<uint8_t>();
      bool group = r.integer<uint8_t>();
      auto dt = r.integer<int16_t>();
      auto frames = r.integer<uint16_t>();
      random_state random{rng(r)};
      auto expected_random = rng(r);
      auto pod = launch_drop_pod(target, group ? 0 : -1, random);
      auto const &actual_random{random.snapshot()};
      if(actual_random.words != expected_random.words || actual_random.first != expected_random.first ||
         actual_random.second != expected_random.second) {
        throw std::runtime_error{"pod launch RNG changed"};
      }
      snapshot(r, pod, w, false, "launch " + std::to_string(i));
      auto ticks = r.integer<uint16_t>();
      total += ticks;
      for(size_t tick{0}; tick < ticks; ++tick) {
        w.events.clear();
        auto done = tick_drop_pod(pod, dt, frames, {111, 222, 333}, w);
        auto label = "pod " + std::to_string(i) + " tick " + std::to_string(tick);
        snapshot(r, pod, w, done, label);
        auto n = r.integer<uint16_t>();
        std::vector<event> expected;
        for(size_t j{0}; j < n; ++j) {
          event e{r.integer<uint8_t>(), r.integer<int16_t>(), {}};
          for(auto &v : e.point) {
            v = r.integer<int32_t>();
          }
          expected.push_back(e);
        }
        if(w.events != expected) {
          throw std::runtime_error{label + " events changed"};
        }
        if(done != (tick + 1 == ticks)) {
          throw std::runtime_error{label + " completion changed"};
        }
      }
    }
    r.require_end();
    std::cout << count << " pod launches and " << total << " flight/opening ticks match original x86\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

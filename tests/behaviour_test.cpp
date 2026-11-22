#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <vector>
#include "resources/binary_reader.h"
#include "simulation/behaviour.h"
using earthsiege2::behaviour;
using earthsiege2::behaviour_driver;
using earthsiege2::behaviour_family;
using earthsiege2::binary_reader;
using earthsiege2::descriptor;
using earthsiege2::initial_aircraft_state;
using earthsiege2::initial_herc_state;
using earthsiege2::read_file;
using earthsiege2::tick_behaviour;
namespace {
void block(binary_reader &f, behaviour const &state, uint16_t jitter) {
  auto index = f.integer<int32_t>();
  auto retained = f.integer<uint8_t>();
  auto countdown = f.integer<int32_t>();
  auto elapsed = f.integer<int32_t>();
  auto scratch = f.take(40);
  bool counted = f.integer<uint8_t>();
  bool first = f.integer<uint8_t>();
  auto tail = f.take(14);
  auto next = f.integer<uint16_t>();
  if(state.index != index || state.retained != retained || state.countdown != countdown ||
     state.elapsed != elapsed || !std::ranges::equal(state.scratch, scratch) || state.counted != counted ||
     state.first != first || !std::ranges::equal(state.tail, tail) || jitter != next) {
    f.fail("behaviour block");
  }
}
struct driver : behaviour_driver {
  bool finished{false};
  std::vector<uint8_t> calls;
  void reassess(behaviour &) override {
    calls.push_back(0);
  }
  void move(behaviour &) override {
    calls.push_back(1);
  }
  auto think(behaviour &)->bool override {
    calls.push_back(2);
    return finished;
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original AI fixture"};
    }
    auto raw = read_file(argv[1]);
    binary_reader f{raw, "behaviour"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2AI001") {
      f.fail("magic");
    }
    auto descriptors = f.integer<uint16_t>();
    for(size_t i{0}; i < descriptors; ++i) {
      auto kind = behaviour_family(f.integer<uint8_t>());
      auto index = f.integer<int16_t>();
      auto name = f.take(f.integer<int16_t>());
      auto dwell = f.integer<int32_t>();
      auto mask = f.integer<uint16_t>();
      auto comm = f.integer<int16_t>();
      bool think = f.integer<uint8_t>();
      bool move = f.integer<uint8_t>();
      bool reassess = f.integer<uint8_t>();
      auto const &d{descriptor(kind, index)};
      if(d.name != std::string_view{reinterpret_cast<char const *>(name.data()), name.size()} ||
         d.dwell != dwell || d.mask != mask || d.comm != comm || d.think != think || d.move != move ||
         d.reassess != reassess) {
        f.fail("descriptor");
      }
    }
    auto installs = f.integer<uint16_t>();
    for(size_t i{0}; i < installs; ++i) {
      auto kind = behaviour_family(f.integer<uint8_t>());
      auto index = f.integer<int16_t>();
      auto jitter = f.integer<uint16_t>();
      behaviour state;
      state.retained = 0xa5;
      state.scratch.fill(0xa5);
      state.tail.fill(0xa5);
      state.counted = true;
      state.install(kind, index, jitter);
      block(f, state, jitter);
      for(int j{0}; j < 5; ++j) {
        state.count_tick();
        block(f, state, jitter);
      }
    }
    auto ticks = f.integer<uint16_t>();
    for(size_t i{0}; i < ticks; ++i) {
      auto kind = behaviour_family(f.integer<uint8_t>());
      auto index = f.integer<int16_t>();
      auto countdown = f.integer<int32_t>();
      auto delta = f.integer<int16_t>();
      bool suppress = f.integer<uint8_t>();
      driver d;
      d.finished = f.integer<uint8_t>();
      uint16_t jitter{0};
      behaviour state;
      state.install(kind, index, jitter);
      state.countdown = countdown;
      tick_behaviour(state, suppress, delta, d);
      block(f, state, jitter);
      bool expected = f.integer<uint8_t>();
      auto calls = f.take(f.integer<uint8_t>());
      if(suppress != expected || !std::ranges::equal(d.calls, calls)) {
        f.fail("dispatch " + std::to_string(i));
      }
    }
    auto choices = f.integer<uint16_t>();
    for(size_t i{0}; i < choices; ++i) {
      auto kind = f.integer<uint8_t>();
      bool player = f.integer<uint8_t>();
      bool flyer = f.integer<uint8_t>();
      bool led = f.integer<uint8_t>();
      auto standing = f.integer<int16_t>();
      auto verb = f.integer<int16_t>();
      auto limit = f.integer<int16_t>();
      bool out = f.integer<uint8_t>();
      auto expected = f.integer<int16_t>();
      bool expected_out = f.integer<uint8_t>();
      int selected{0};
      if(kind) {
        auto state = initial_aircraft_state(verb, out);
        selected = state ? int(*state) : 0;
      } else {
        auto state = initial_herc_state(player, flyer, led, standing, verb, limit);
        selected = state ? int(*state) : 0;
      }
      if(selected != expected || out != expected_out) {
        f.fail("selection " + std::to_string(i));
      }
    }
    f.require_end();
    std::cout << descriptors << " original descriptors, " << installs << " installs, " << ticks
              << " AI ticks and " << choices << " initial selections match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

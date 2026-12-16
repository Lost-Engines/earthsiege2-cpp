#include <array>
#include <cstdlib>
#include <iostream>
#include "resources/binary_reader.h"
#include "simulation/mission_tick.h"
#include "simulation/mission_clock.h"
using earthsiege2::actor_pool;
using earthsiege2::binary_reader;
using earthsiege2::mission_tick_driver;
using earthsiege2::mission_tick_state;
using earthsiege2::read_file;
using earthsiege2::run_mission_tick;
struct oracle_driver : mission_tick_driver {
  mission_tick_state state;
  int input_freeze{0};
  bool abort{false};
  bool player_dead{false};
  bool death_done{false};
  bool outnumbered_kills{false};
  int16_t tape_delta{0};
  int16_t status_value{0};
  int16_t button{0};
  std::vector<uint8_t> wait;
  std::vector<uint8_t> deploys;
  std::vector<uint8_t> herc_dead;
  std::array<size_t, 9> counts{};
  std::array<std::vector<uint8_t>, 7> ended;
  std::array<std::vector<uint8_t>, 7> queued;
  std::array<std::vector<uint8_t>, 2> group;
  std::vector<std::array<int16_t, 2>> events;
  void event(int id, int value = -1) {
    events.push_back({int16_t(id), int16_t(value)});
  }
  auto input()->int16_t override {
    event(9);
    return tape_delta;
  }
  auto oldest(actor_pool p)->std::optional<size_t> override {
    return counts[size_t(p)] ? std::optional<size_t>{0} : std::nullopt;
  }
  auto newer(actor_pool p, size_t id)->std::optional<size_t> override {
    return id + 1 < counts[size_t(p)] ? std::optional{id + 1} : std::nullopt;
  }
  auto effect(actor_pool p, size_t id)->bool override {
    event(int(p), int(id));
    return ended[size_t(p)][id];
  }
  void defer_remove(actor_pool p, size_t id) override {
    queued[size_t(p)].push_back(uint8_t(id));
  }
  auto groups() const->size_t override {
    return wait.size();
  }
  auto waiting(size_t g) const->bool override {
    return wait[g];
  }
  auto group_of(actor_pool p, size_t id) const->size_t override {
    return group[p == actor_pool::structures ? 0 : 1][id];
  }
  void structure(size_t id) override {
    event(7, int(id));
  }
  void deploy(size_t id) override {
    event(10, int(id));
    if(deploys[id]) {
      wait[id] = false;
    }
  }
  void orders(size_t id) override {
    event(11, int(id));
  }
  auto player_input(mission_tick_state &s)->bool override {
    event(12);
    if(input_freeze >= 0) {
      s.frozen = input_freeze;
    }
    return abort;
  }
  void action_timers() override {
    event(13);
  }
  void actions() override {
    event(14);
  }
  void view() override {
    event(15);
  }
  void detection() override {
    event(16);
  }
  void systems(size_t id) override {
    event(17, int(id));
  }
  auto player() const->size_t override {
    return 0;
  }
  auto dead(size_t id) const->bool override {
    return id ? bool(herc_dead[id]) : player_dead;
  }
  auto status()->int override {
    event(18);
    return status_value;
  }
  void outnumbered_damage() override {
    event(19);
    player_dead = outnumbered_kills;
  }
  auto death_camera()->bool override {
    event(20);
    return death_done;
  }
  auto alert(int status)->int override {
    event(21, status);
    event(22);
    return button;
  }
};
// Captured with tools/check_live_clock.py in the analysis tree.
static void check_clock() {
  uint64_t const start = 1000;
  uint64_t now = start;
  earthsiege2::mission_clock clock{start};
  for(auto [ms, expected] : std::array<std::array<int, 2>, 14>{{
      {40, 81}, {41, 83}, {50, 102}, {80, 163}, {100, 204}, {120, 245},
      {125, 256}, {219, 448}, {220, 450}, {250, 450}, {500, 450},
      {16000, 64}, {32768, 64}, {65576, 81}}}) {
    if(clock.advance(now + 39)) {
      throw std::runtime_error{"early mission frame"};
    }
    now += ms;
    if(clock.advance(now) != expected || clock.advance(now) ||
       clock.presentation(now) != (now - start) / 16) {
      throw std::runtime_error{"live mission clock"};
    }
  }
}
int main(int argc, char **argv) {
  try {
    check_clock();
    if(argc != 2) {
      throw std::runtime_error{"expected original tick fixture"};
    }
    auto raw = read_file(argv[1]);
    binary_reader f{raw, "mission ticks"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2TIK01") {
      f.fail("magic");
    }
    auto records = f.integer<uint32_t>();
    size_t passes{0};
    auto array{[&](size_t n){
      auto b = f.take(n);
      return std::vector<uint8_t>{b.begin(), b.end()};
    }};
    for(uint32_t i{0}; i < records; ++i) {
      oracle_driver d;
      d.state.frozen = f.integer<uint8_t>();
      d.state.step = f.integer<uint8_t>();
      d.state.playback = f.integer<uint8_t>();
      d.input_freeze = f.integer<int8_t>();
      d.abort = f.integer<uint8_t>();
      d.player_dead = f.integer<uint8_t>();
      d.death_done = f.integer<uint8_t>();
      d.outnumbered_kills = f.integer<uint8_t>();
      d.state.delta = f.integer<int16_t>();
      d.tape_delta = f.integer<int16_t>();
      d.status_value = f.integer<int16_t>();
      d.button = f.integer<int16_t>();
      auto groups = f.integer<uint16_t>();
      d.wait = array(groups);
      d.deploys = array(groups);
      for(auto &count : d.counts) {
        count = f.integer<uint16_t>();
      }
      for(size_t j{0}; j < 7; ++j) {
        d.ended[j] = array(d.counts[j]);
      }
      d.group[0] = array(d.counts[7]);
      d.group[1] = array(d.counts[8]);
      d.herc_dead = array(d.counts[8]);
      auto count = f.integer<uint32_t>();
      std::vector<std::array<int16_t, 2>> events;
      for(uint32_t j{0}; j < count; ++j) {
        events.push_back({f.integer<int16_t>(), f.integer<int16_t>()});
      }
      std::array<std::vector<uint8_t>, 7> queued;
      for(auto &q : queued) {
        q = array(f.integer<uint16_t>());
      }
      bool frozen = f.integer<uint8_t>(), step = f.integer<uint8_t>(), dead = f.integer<uint8_t>(),
           finished = f.integer<uint8_t>();
      int16_t delta = f.integer<int16_t>();
      auto wait = array(groups);
      bool actual = run_mission_tick(d.state, d);
      if(actual != finished || d.state.frozen != frozen || d.state.step != step || d.state.delta != delta ||
         d.player_dead != dead || d.wait != wait || d.queued != queued || d.events != events) {
        f.fail("tick mismatch " + std::to_string(i));
      }
      passes += events.size();
    }
    f.require_end();
    std::cout << records << " original ticks and " << passes << " ordered subsystem visits match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

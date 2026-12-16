#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "render/panel_lifecycle.h"
#include "resources/binary_reader.h"
using earthsiege2::binary_reader;
using earthsiege2::cockpit_panels;
using earthsiege2::cockpit_power;
using earthsiege2::mfd_dropout_sequences;
using earthsiege2::panel_dropout;
using earthsiege2::panel_power;
using earthsiege2::panel_sequence;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::scanner_power_sequence;
using earthsiege2::weapon_dropout_sequence;
using earthsiege2::weapon_panel_input;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"fixture required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2PAN01") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<uint32_t>();}};
  std::string section;
  int case_id{0};
  auto check{[&](uint32_t actual){
    auto expected = word();
    if(actual != expected) {
      throw std::runtime_error{section + " case " + std::to_string(case_id) + ": " + std::to_string(actual) +
                               " != " + std::to_string(expected)};
    }
  }};
  auto seq_check{[&](panel_sequence const &s){
    for(auto v : std::array<uint32_t, 7>{uint32_t(s.state), uint32_t(s.sequence), uint32_t(s.cursor), s.start,
                                         s.elapsed, s.deadline, uint32_t(s.painted)}) {
      check(v);
    }
  }};
  auto count = word();
  section = "ramps";
  for(case_id = 0; case_id < int(count); ++case_id) {
    auto elapsed = word();
    auto kind = word();
    std::array values{int(word()), int(word())};
    panel_power p{true, false, 10000};
    std::array<int, 2> got{};
    if(kind == 2) {
      got = p.shields(10000 + elapsed, values);
    } else {
      got[0] = p.charge(10000 + elapsed, values[0]);
    }
    check(got[0]);
    check(got[1]);
    check(p.done);
  }
  count = word();
  section = "compass";
  for(case_id = 0; case_id < int(count); ++case_id) {
    auto elapsed = word();
    auto heading = word();
    panel_power p;
    p.armed = word();
    p.done = word();
    p.start = 10000;
    check(p.heading(10000 + elapsed, uint16_t(heading)));
    check(p.done);
  }
  count = word();
  auto steps = word();
  section = "arming";
  for(unsigned i{0}; i < count; ++i) {
    cockpit_power p;
    p.start = word();
    auto mask = word();
    for(unsigned j{0}; j < steps; ++j) {
      case_id = int(i * steps + j);
      auto now = word();
      p.tick(now, mask);
      for(auto const &r : p.rows) {
        check(r.armed);
        check(r.start);
      }
      for(auto const *r : std::array{&p.shield, &p.hud, &p.mfd}) {
        check(r->armed);
        check(r->start);
      }
      check(p.complete);
      check(p.complete ? 33 : -1);
    }
  }
  count = word();
  steps = word();
  section = "dropout";
  for(unsigned i{0}; i < count; ++i) {
    auto kind = word();
    random_state random{int16_t(word())};
    panel_dropout d;
    auto mfd = mfd_dropout_sequences();
    auto s = kind == 1 ? weapon_dropout_sequence() : kind >= 2 ? mfd[kind - 1] : panel_sequence{};
    d.selectors = kind == 2 ? std::array{2, 3} : kind == 3 ? std::array{4, 5} : std::array{0, 1};
    for(unsigned j{0}; j < steps; ++j) {
      case_id = int(i * steps + j);
      auto now = word();
      int condition = word();
      for(auto &r : d.ranges) {
        r = int(word());
      }
      s.painted = -1;
      d.tick(condition, now, random, kind ? &s : nullptr);
      check(d.dark);
      check(d.previous);
      check(d.deadline);
      seq_check(s);
    }
    auto const &state{random.snapshot()};
    for(auto v : state.words) {
      if(v != f.integer<uint16_t>()) {
        throw std::runtime_error{"RNG word mismatch"};
      }
    }
    if(state.first != f.integer<uint8_t>() || state.second != f.integer<uint8_t>()) {
      throw std::runtime_error{"RNG tap mismatch"};
    }
  }
  count = word();
  steps = word();
  section = "scanner";
  for(unsigned i{0}; i < count; ++i) {
    auto s = scanner_power_sequence();
    s.begin(word());
    for(unsigned j{0}; j < steps; ++j) {
      case_id = int(i * steps + j);
      auto now = word();
      check(s.step(now));
      seq_check(s);
    }
  }
  // Joined visibility gates: hidden MFD time is caught up when it returns;
  // the HDD still consumes dropout rolls while the forward window is shown.
  std::array<weapon_panel_input, 10> weapons;
  weapons[0] = {0, 1024};
  weapons[1] = {2, 0};
  weapons[2] = {1, 2500};
  cockpit_panels live;
  random_state random;
  auto update{[&](uint32_t now, int view = 0, int sensor = 0, int mode = 3){
    live.update(now, view, false, false, mode, sensor, weapons, {512, 512}, 0x4000, random);
  }};
  auto require{[](bool ok, char const *message){
    if(!ok) {
      throw std::runtime_error{message};
    }
  }};
  update(1);
  require(!live.rows[0].armed && live.scanner_frame == 0, "initial console state");
  update(21);
  require(!live.rows[0].armed, "row threshold equality");
  update(22);
  require(live.rows[0].armed && live.rows[0].charge == 0, "first row arm");
  update(30, 1);
  require(live.scanner_frame == -1, "hidden scanner serviced");
  update(150);
  require(live.scanner_frame == 9, "scanner did not skip expired frames");
  update(151);
  require(live.mfd_blocked, "final scanner frame was not held");
  update(152);
  require(live.mfd_ready, "scanner failed to hand over to live page");
  update(1000);
  require(live.shields == std::array{512, 512} && live.rows[2].charge == 2500, "startup did not finish");
  int hud_dark{0};
  int hdd_dark{0};
  int mfd_dark{0};
  int row_dark{0};
  for(uint32_t now{1001}; now < 6000; ++now) {
    update(now, 0, 3);
    hud_dark += live.hud_dark;
    hdd_dark += live.hdd_dark;
    mfd_dark += live.mfd_blocked;
    row_dark += live.rows[0].dark;
  }
  require(hud_dark && hdd_dark && mfd_dark && row_dark, "damaged sensor did not interrupt every display");
  cockpit_panels flyer{true};
  random_state other;
  flyer.update(1, 0, false, false, 3, 0, weapons, {512, 512}, 0x4000, other);
  require(flyer.mfd_ready && flyer.rows[0].armed && flyer.rows[0].charge == 1024 && flyer.heading == 0x4000 &&
              flyer.shields == std::array{512, 512},
          "Razor did not bypass startup");
  // First frame after destruction in TRAIN7. Only the HUD schedules a
  // dropout. Hidden rows stay idle and the next outside frame consumes none.
  cockpit_panels outside{true};
  random_state state;
  auto const first = state.snapshot().first;
  outside.update(9781, 4, false, true, 3, 4, weapons, {}, 0, state);
  auto const values = outside.diagnostics();
  require(values[12][1] > 9781 && values[0][1] == 0 && state.snapshot().first == first + 1,
          "HUD dropout on the death view transition");
  outside.update(9784, 4, false, false, 3, 4, weapons, {}, 0, state);
  require(state.snapshot().first == first + 1, "hidden HUD consumed a second draw");
  f.require_end();
  std::cout << "47,104 original panel lifecycle observations and complete dropout RNG histories match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

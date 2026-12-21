#include <cstdlib>
#include <iostream>
#include "render/alert_panel.h"
using earthsiege2::alert_art;
using earthsiege2::alert_panel_state;
using earthsiege2::binary_reader;
using earthsiege2::framebuffer;
using earthsiege2::read_file;
using earthsiege2::resource_store;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"data and fixture required"};
  }
  resource_store resources{argv[1]};
  alert_art art{resources};
  auto raw = read_file(argv[2]);
  binary_reader f{raw};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2ALRT1") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  int cases = word();
  int observations{0};
  for(int c{0}; c < cases; ++c) {
    int status = word();
    int lines = word();
    std::optional<std::vector<std::string>> text;
    if(lines >= 0) {
      text.emplace();
      for(int i{0}; i < lines; ++i) {
        auto b = f.take(word());
        text->emplace_back(b.begin(), b.end());
      }
    }
    alert_panel_state s{status};
    auto r = art.bounds(status);
    auto check{[&](int actual, std::string const &name){
      int expected = word();
      if(actual != expected) {
        throw std::runtime_error{"case " + std::to_string(c) + " observation " +
                                 std::to_string(observations) + " " + name + ": " + std::to_string(actual) +
                                 " != " + std::to_string(expected)};
      }
    }};
    auto snapshot{[&]{
      check(r.left, "left");
      check(r.top, "top");
      check(r.right, "right");
      check(r.bottom, "bottom");
      check(s.focus, "focus");
      check(0, "cancel");
      check(s.close, "close");
      check(s.pending, "pending");
      auto b = art.button(s, s.focus);
      check((b.left + b.right) / 2, "pointer x");
      check((b.top + b.bottom) / 2, "pointer y");
      check(s.count, "buttons");
      for(int i{0}; i < s.count; ++i) {
        auto b = art.button(s, i);
        check(b.left - r.left, "button left");
        check(b.top - r.top, "button top");
        check(b.right - r.left, "button right");
        check(b.bottom - r.top, "button bottom");
        check(s.states[i], "state");
      }
      ++observations;
    }};
    snapshot();
    uint32_t now{1000};
    int steps = word();
    for(int i{0}; i < steps; ++i) {
      auto command = word();
      bool trigger = word();
      bool second = word();
      int elapsed = word();
      s.event(command, trigger, second, now);
      snapshot();
      now += elapsed;
      s.present(now);
      snapshot();
    }
    framebuffer frame;
    frame.clear(23);
    art.paint(frame, s, text);
    std::vector<uint8_t> expected;
    int runs = word();
    for(int i{0}; i < runs; ++i) {
      int n = word();
      auto v = f.integer<uint8_t>();
      expected.insert(expected.end(), n, v);
    }
    if(expected.size() != frame.pixels().size()) {
      throw std::runtime_error{"bad raster extent"};
    }
    size_t different{0};
    size_t first{0};
    for(size_t i{0}; i < expected.size(); ++i) {
      if(expected[i] != frame.pixels()[i]) {
        if(!different) {
          first = i;
        }
        ++different;
      }
    }
    if(different) {
      throw std::runtime_error{"case " + std::to_string(c) + " raster: " + std::to_string(different) +
                               " different pixels, first " + std::to_string(first % 640) + "," +
                               std::to_string(first / 640) + " expected " + std::to_string(expected[first]) +
                               " actual " + std::to_string(frame.pixels()[first])};
    }
  }
  f.require_end();
  // DEMO2 selects Continue with eleven held-trigger polls, then releases.
  alert_panel_state brief{9, 100};
  for(uint32_t now = 100; now <= 120; now += 2) {
    brief.event(0, true, false, now);
    if(brief.present(now) || brief.close) throw std::runtime_error{"held Continue flashed on screen"};
  }
  if(brief.present(120) || brief.close != 2) throw std::runtime_error{"Continue on release"};
  alert_panel_state waiting{9, 100};
  if(waiting.present(100) || !waiting.present(101) || waiting.present(102) || !waiting.present(103)) {
    throw std::runtime_error{"alert refresh cadence"};
  }
  std::cout << cases << " original alert rasters and " << observations
            << " layout/input/close observations match\n";
  return EXIT_SUCCESS;
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

#include <cstdlib>
#include <iostream>
#include "resources/binary_reader.h"
#include "simulation/squad_radio.h"
using earthsiege2::binary_reader;
using earthsiege2::radio_hooks;
using earthsiege2::read_file;
using earthsiege2::service_radio;
using earthsiege2::squad_radio;
struct hooks : radio_hooks {
  std::array<int, 3> frames;
  std::array<int, 3> starts;
  std::array<int, 3> flushes;
  bool playing{false};
  std::vector<std::vector<int>> events;
  void service_speech() override {
    events.push_back({0});
  }
  auto start_speech(int i)->bool override {
    events.push_back({1, i});
    return starts[i];
  }
  auto speech_frame(int i)->int override {
    events.push_back({2, i});
    return frames[i];
  }
  void ready(int i) override {
    events.push_back({3, i});
  }
  void cancel(int i) override {
    events.push_back({4, i});
  }
  auto static_playing()->bool override {
    events.push_back({5});
    return playing;
  }
  void hiss() override {
    events.push_back({6});
  }
  void idle(int i) override {
    events.push_back({7, i});
  }
  auto flush(int i)->bool override {
    events.push_back({8, i});
    return flushes[i];
  }
  void static_frame(int i) override {
    events.push_back({9, i});
  }
  void portrait(int i, int frame) override {
    events.push_back({10, i, frame});
  }
  void scream(int i) override {
    events.push_back({11, i});
  }
};
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"radio fixture required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2RAD01") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  int count = word();
  for(int i{0}; i < count; ++i) {
    squad_radio s;
    hooks h;
    int now = word();
    s.speaker = word();
    s.repaint = word();
    h.playing = word();
    for(int j{0}; j < 3; ++j) {
      auto &b{s.boxes[j]};
      b.occupied = word();
      b.destroyed = word();
      b.comms_out = word();
      b.message = word();
      b.token = word();
      b.phase = word();
      b.previous = word();
      b.deadline = word();
      h.frames[j] = word();
      h.starts[j] = word();
      h.flushes[j] = word();
    }
    service_radio(s, now, h);
    if(s.speaker != word() || int(s.repaint) != word()) {
      throw std::runtime_error{"radio publication mismatch " + std::to_string(i)};
    }
    for(auto const &b : s.boxes) {
      if(b.phase != word() || b.previous != word() || b.deadline != uint32_t(word()) ||
         int(b.comms_out) != word()) {
        throw std::runtime_error{"radio state mismatch " + std::to_string(i)};
      }
    }
    int n = word();
    std::vector<std::vector<int>> expected;
    for(int j{0}; j < n; ++j) {
      int len = word();
      std::vector<int> e;
      while(len--) {
        e.push_back(word());
      }
      expected.push_back(e);
    }
    if(h.events != expected) {
      throw std::runtime_error{"radio dispatch mismatch " + std::to_string(i)};
    }
  }
  f.require_end();
  std::cout << count << " original three-box radio service cases match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

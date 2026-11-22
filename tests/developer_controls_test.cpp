#include <cstdlib>
#include <iostream>
#include "resources/binary_reader.h"
#include "simulation/developer_controls.h"
using earthsiege2::binary_reader;
using earthsiege2::developer_command;
using earthsiege2::developer_state;
using earthsiege2::developer_subject;
using earthsiege2::read_file;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"expected native developer-control fixture"};
  }
  auto raw = read_file(argv[1]);
  binary_reader f{raw, "developer controls"};
  auto magic = f.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2DEV01") {
    f.fail("magic");
  }
  auto integer{[&]{return f.integer<int32_t>();}};
  auto histories = integer();
  auto steps = integer();
  for(int history{0}; history < histories; ++history) {
    auto count = integer();
    developer_state s;
    s.frozen = integer();
    s.step = integer();
    s.component = int16_t(integer());
    std::vector<developer_subject> subjects;
    for(int i{0}; i < count; ++i) {
      developer_subject a;
      a.id = i;
      a.herc = integer();
      a.side = int16_t(integer());
      a.waiting = integer();
      a.destroyed = integer();
      for(auto &v : a.position) {
        v = integer();
      }
      for(auto &v : a.angles) {
        v = int16_t(integer());
      }
      subjects.push_back(a);
    }
    for(int step{0}; step < steps; ++step) {
      auto key = integer();
      bool enabled = integer();
      bool playback = integer();
      bool recording = integer();
      auto viewed = integer();
      auto action = developer_command(s, key, enabled, playback, recording, subjects, 0, viewed);
      std::vector<int32_t> actual{s.frozen, s.step, s.component, s.move_step, s.turn_step,
                                  action.damaged, action.component, action.amount, action.attacker};
      for(auto const &a : subjects) {
        actual.insert(actual.end(), a.position.begin(), a.position.end());
        actual.insert(actual.end(), a.angles.begin(), a.angles.end());
      }
      for(size_t i{0}; i < actual.size(); ++i) {
        auto expected = integer();
        if(actual[i] != expected) {
          f.fail("history " + std::to_string(history) + " step " + std::to_string(step) +
                 " key " + std::to_string(key) + " field " + std::to_string(i) +
                 " got " + std::to_string(actual[i]) + " expected " + std::to_string(expected));
        }
      }
    }
  }
  f.require_end();
  std::cout << histories * steps << " native developer-command events match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

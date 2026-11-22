#include <array>
#include <cstdlib>
#include <iostream>
#include <memory>
#include "resources/binary_reader.h"
#include "simulation/message_port.h"
using earthsiege2::binary_reader;
using earthsiege2::computer_messages;
using earthsiege2::message_port;
using earthsiege2::read_file;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"message fixture required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2MSG01") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  int count = word();
  std::unique_ptr<computer_messages> computer;
  std::vector<std::vector<int>> events;
  for(int step{0}; step < count; ++step) {
    int op = word();
    int now = word();
    int mode = word();
    bool dead = word();
    bool external = word();
    int id = word();
    int subject = word();
    std::array<uint8_t, 8> attrs;
    for(auto &a : attrs) {
      a = word();
    }
    int expected_return = word();
    int answer{-1};
    events.clear();
    if(op == 0) {
      computer = std::make_unique<computer_messages>();
      computer->right = 440;
      computer->tone = [&](int id){events.push_back({0, id});};
      computer->speak = [&](int clip){events.push_back({1, clip, 100});};
    }
    auto &c{*computer};
    c.mode = mode;
    c.disabled = dead;
    c.external = external;
    if(op == 1) {
      c.port.post(subject, "MESSAGE " + std::to_string(id) + " FROM " + std::to_string(subject), attrs, now);
    } else if(op == 2) {
      c.update(now);
    } else if(op == 3) {
      answer = c.port.withdraw(id, subject);
    }
    auto current = c.port.current();
    std::array<int32_t, 12> actual{current ? current->id : -1,
                                   current ? current->subject : -1,
                                   c.port.shown,
                                   c.port.due,
                                   c.port.ready,
                                   c.port.cancelled,
                                   c.port.suppressed,
                                   c.blink,
                                   int32_t(c.last_at),
                                   c.last_id,
                                   int32_t(c.shown_at),
                                   c.scroll_x};
    for(size_t i{0}; i < actual.size(); ++i) {
      int expected = word();
      if(actual[i] != expected) {
        throw std::runtime_error{"state " + std::to_string(step) + " field " + std::to_string(i) + ": " +
                                 std::to_string(actual[i]) + " != " + std::to_string(expected)};
      }
    }
    if(answer != expected_return) {
      throw std::runtime_error{"withdraw mismatch"};
    }
    int size = word();
    if(size != int(c.port.queued().size())) {
      throw std::runtime_error{"queue size mismatch " + std::to_string(step)};
    }
    for(auto const &m : c.port.queued()) {
      std::array<int32_t, 9> entry{m.id,
                                   m.subject,
                                   m.variant,
                                   m.priority,
                                   int32_t(m.min_time),
                                   int32_t(m.max_time),
                                   int32_t(m.min_wait),
                                   int32_t(m.max_wait),
                                   m.clip};
      for(size_t j{0}; j < entry.size(); ++j) {
        if(entry[j] != word()) {
          throw std::runtime_error{"queue content mismatch " + std::to_string(step) + " field " +
                                   std::to_string(j)};
        }
      }
    }
    auto text = f.take(word());
    if(c.text != std::string(text.begin(), text.end())) {
      throw std::runtime_error{"text mismatch"};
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
    if(expected != events) {
      throw std::runtime_error{"speech/tone mismatch " + std::to_string(step)};
    }
  }
  f.require_end();
  // The native ten-slot pool corrupts reused records at overflow. Owned entries
  // must keep the nine earlier messages and replace only the final waiting one.
  message_port q;
  std::array<uint8_t, 8> a{0, 0, 0, 1, 2, 0, 20, 0};
  for(int i{0}; i < 10; ++i) {
    a[0] = i;
    q.post(0, "", a, 0);
  }
  q.withdraw(2, 0);
  a[0] = 10;
  q.post(0, "", a, 0);
  a[0] = 11;
  q.post(0, "", a, 0);
  std::vector<int> ids;
  for(auto const &m : q.queued()) {
    ids.push_back(m.id);
  }
  if(ids != std::vector<int>{0, 1, 3, 4, 5, 6, 7, 8, 9, 11}) {
    throw std::runtime_error{"overflow repair failed"};
  }
  message_port priority;
  for(int i{0}; i < 5; ++i) {
    a[0] = i;
    a[2] = 5;
    priority.post(0, "", a, 0);
  }
  a[0] = 5;
  a[2] = 0;
  priority.post(0, "", a, 0);
  ids.clear();
  for(auto const &m : priority.queued()) {
    ids.push_back(m.id);
  }
  if(ids != std::vector<int>{5, 0, 1, 2, 3, 4}) {
    throw std::runtime_error{"priority insertion lost a waiting entry"};
  }
  std::cout << count << " original queue/ticker history steps match; overflow repair checked\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

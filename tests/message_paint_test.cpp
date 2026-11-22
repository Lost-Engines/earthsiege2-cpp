#include <cstdlib>
#include <iostream>
#include "render/cockpit_messages.h"
using earthsiege2::binary_reader;
using earthsiege2::cockpit_messages;
using earthsiege2::combat_event_kind;
using earthsiege2::computer_message_plan;
using earthsiege2::computer_messages;
using earthsiege2::read_file;
using earthsiege2::read_font;
using earthsiege2::rectangle;
using earthsiege2::resource_store;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"fixture and resources required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2MSGP1") {
    throw std::runtime_error{"bad fixture"};
  }
  resource_store r{argv[2]};
  cockpit_messages messages{r};
  messages.handle({combat_event_kind::message, 42, -1, 46}, 0);
  if(messages.computer.port.queued().size() != 1 || messages.computer.port.queued().front().id != 46) {
    throw std::runtime_error{"selected enemy's destruction warning was discarded"};
  }
  messages.handle({combat_event_kind::squad_message, 1, -1, 15}, 0);
  messages.handle({combat_event_kind::message, -1, 1, 1}, 0);
  if(messages.computer.port.queued().size() != 1) {
    throw std::runtime_error{"pilot/command line sent to computer channel"};
  }
  auto face = read_font(r.read("hfn/cpred.hfn"));
  std::array<uint8_t, 27> colours;
  binary_reader cd{r.read("dat/colors.dat")};
  for(auto &c : colours) {
    c = cd.integer<int16_t>();
  }
  auto word{[&]{return f.integer<int32_t>();}};
  int count = word();
  for(int i{0}; i < count; ++i) {
    rectangle rect{word(), word(), word(), word()};
    int id = word();
    computer_messages c;
    c.blink = word();
    int now = word();
    c.scroll_x = word();
    bool shown = word();
    bool suppressed = word();
    bool transition = word();
    auto text = f.take(word());
    c.text = std::string(text.begin(), text.end());
    std::array<uint8_t, 8> a{uint8_t(id), 0, 0, 3, 6, 0, 20, 1};
    c.port.post(0, c.text, a, 0);
    c.port.tick(0);
    c.port.shown = shown;
    c.port.suppressed = suppressed;
    auto actual = computer_message_plan(c, rect, face, colours, now, transition);
    std::vector<std::vector<int32_t>> expected;
    int n = word();
    for(int j{0}; j < n; ++j) {
      int len = word();
      std::vector<int32_t> v;
      while(len--) {
        v.push_back(word());
      }
      expected.push_back(v);
    }
    if(actual != expected) {
      throw std::runtime_error{"paint mismatch " + std::to_string(i)};
    }
  }
  f.require_end();
  std::cout << count << " original ticker paint plans match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

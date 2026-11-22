#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/speech_timeline.h"
using earthsiege2::binary_reader;
using earthsiege2::read_file;
using earthsiege2::resource_store;
using earthsiege2::speech_timeline;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"fixture and resources required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  resource_store resources{argv[2]};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2SNC01") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<uint32_t>();}};
  auto count = word();
  size_t checks{0};
  for(uint32_t i{0}; i < count; ++i) {
    auto n = word();
    auto name = f.take(n);
    std::string path(name.begin(), name.end());
    auto start = word();
    auto steps = word();
    speech_timeline s;
    s.start(resources.read(path), start);
    for(uint32_t j{0}; j < steps; ++j) {
      auto now = word();
      auto deadline = word();
      int frame = int32_t(word());
      auto cursor = word();
      if(j) {
        s.service(now);
      }
      if(s.deadline != deadline || s.frame != frame || s.cursor != cursor) {
        throw std::runtime_error{"SNC mismatch: " + path + " step " + std::to_string(j)};
      }
      ++checks;
    }
  }
  f.require_end();
  speech_timeline a;
  speech_timeline b;
  std::vector<uint8_t> source{4, 0, 0, 0, 1, 10, 2, 10};
  a.start(source, 100);
  b.start(source, 101);
  a.service(110);
  b.service(111);
  a.service(120);
  b.service(121);
  if(a.frame != -1 || b.frame != -1) {
    throw std::runtime_error{"overlapping timers did not finish"};
  }
  std::cout << count << " original portrait histories, " << checks
            << " observations match; independent timers finish\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

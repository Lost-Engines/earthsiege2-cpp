#include <cstdlib>
#include <iostream>
#include "resources/binary_reader.h"
#include "simulation/effect_pool.h"
using earthsiege2::binary_reader;
using earthsiege2::effect_pool;
using earthsiege2::read_file;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"expected original fire-pool fixture"};
  }
  auto data = read_file(argv[1]);
  binary_reader file{data, "original fire pool"};
  auto magic = file.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), magic.size()} != "ES2FPL01") {
    file.fail("magic");
  }
  auto histories = file.integer<uint32_t>();
  size_t operations{0};
  auto less{[](int16_t a, int16_t b){return a < b;}};
  for(uint32_t i{0}; i < histories; ++i) {
    effect_pool<int16_t, 10> pool;
    auto count = file.integer<uint16_t>();
    for(unsigned step{0}; step < count; ++step) {
      auto op = file.integer<uint8_t>();
      auto slot = file.integer<uint8_t>();
      auto loops = file.integer<int16_t>();
      if(op == 0) {
        if(pool.allocate_or_replace(less) != slot) {
          file.fail("replacement differs in history " + std::to_string(i));
        }
        pool.get(slot) = loops;
      } else if(op == 1) {
        pool.release(slot);
      } else if(op == 2) {
        pool.get(slot) = loops;
      } else {
        file.fail("operation");
      }
      auto length = file.integer<uint8_t>();
      std::vector<size_t> expected;
      for(unsigned j{0}; j < length; ++j) {
        expected.push_back(file.integer<uint8_t>());
      }
      std::vector<size_t> actual;
      for(auto id = pool.oldest(); id; id = pool.newer(*id)) {
        actual.push_back(*id);
      }
      if(actual != expected || pool.size() != length) {
        file.fail("creation order differs in history " + std::to_string(i));
      }
      ++operations;
    }
  }
  file.require_end();
  // The original leaves a queued old pointer referring to the new occupant.
  // Our deliberate fix keeps that replacement alive through the next flush.
  effect_pool<int16_t, 10> pool;
  for(int i{0}; i < 10; ++i) {
    pool.get(pool.allocate_or_replace(less)) = 30;
  }
  pool.get(3) = 1;
  pool.defer(3);
  if(pool.allocate_or_replace(less) != 3) {
    throw std::runtime_error{"pending victim selection"};
  }
  pool.flush();
  if(pool.size() != 10 || pool.pending(3)) {
    throw std::runtime_error{"replacement retained the old deletion"};
  }
  std::cout << histories << " original fire-pool histories, " << operations
            << " operations and stale-deletion repair pass\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

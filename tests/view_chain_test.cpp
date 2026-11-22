#include <cstdlib>
#include <iostream>
#include "resources/binary_reader.h"
#include "simulation/view_chain.h"
using earthsiege2::binary_reader;
using earthsiege2::camera_subject;
using earthsiege2::read_file;
using earthsiege2::view_chain;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"fixture required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2VCH01") {
    throw std::runtime_error{"view-chain fixture signature"};
  }
  auto integer = [&]{ return f.integer<int32_t>(); };
  int histories = integer(), steps = integer(), observations{};
  for(int h = 0; h < histories; ++h) {
    int count = integer(), n = integer();
    std::vector<camera_subject> subjects;
    for(int i = 0; i < n; ++i) {
      camera_subject s;
      s.id = integer();
      s.group = integer();
      s.height = integer();
      for(auto &v : s.eye) {
        v = int16_t(integer());
      }
      for(auto &v : s.centre) {
        v = int16_t(integer());
      }
      subjects.push_back(s);
    }
    view_chain chain{0, size_t(count), subjects[0]};
    auto check = [&](int step, int pass){
      std::vector<int> actual{
          chain.mode,          chain.control,         chain.preferred,      chain.pending,
          chain.chosen,        chain.viewed,          chain.follow_chosen,  chain.caption_frames,
          int(chain.active()), chain.caption_subject, chain.caption_control};
      for(auto const &slot : chain.retained()) {
        auto const &c = slot.camera;
        actual.push_back(slot.subject);
        actual.push_back(c.mode);
        for(auto v : c.position) {
          actual.push_back(v);
        }
        for(auto v : c.angles) {
          actual.push_back(v);
        }
        actual.push_back(c.distance);
        actual.push_back(c.speed);
        for(auto v : c.orbit) {
          actual.push_back(v);
        }
        for(auto v : c.rates) {
          actual.push_back(v);
        }
        for(auto v : c.centre) {
          actual.push_back(v);
        }
        for(auto v : c.eye) {
          actual.push_back(v);
        }
        actual.push_back(c.locked);
      }
      for(size_t i = 0; i < actual.size(); ++i) {
        int expected = integer();
        if(actual[i] != expected) {
          throw std::runtime_error{"history " + std::to_string(h) + " step " + std::to_string(step) +
                                   " pass " + std::to_string(pass) + " field " + std::to_string(i) + ": " +
                                   std::to_string(actual[i]) + " != " + std::to_string(expected)};
        }
      }
      ++observations;
    };
    for(int step = 0; step < steps; ++step) {
      auto &c = chain.current();
      for(auto &v : c.position) {
        v = integer();
      }
      for(auto &v : c.angles) {
        v = int16_t(integer());
      }
      c.distance = int16_t(integer());
      c.speed = int16_t(integer());
      for(auto &v : c.orbit) {
        v = int16_t(integer());
      }
      for(auto &v : c.rates) {
        v = int16_t(integer());
      }
      c.locked = integer();
      int key = integer();
      bool developer = integer();
      int q = integer();
      if(chain.command(key, developer, subjects) != q) {
        throw std::runtime_error{"queued command differs"};
      }
      check(step, 0);
      chain.apply(q >= 0, subjects);
      check(step, 1);
      chain.apply(false, subjects);
      check(step, 2);
    }
  }
  f.require_end();
  std::cout << observations << " original view-chain states match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

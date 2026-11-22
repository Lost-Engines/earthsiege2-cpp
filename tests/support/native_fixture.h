#pragma once
#include "combat_fixture.h"
namespace earthsiege2::fixture {
struct native_capture {
  binary_reader &f;
  std::string where;
  void check(int64_t got, int64_t expected, std::string const &name) {
    if(got != expected) {
      f.fail(where + " " + name + ": got " + std::to_string(got) + " expected " + std::to_string(expected));
    }
  }
  template <typename T> auto vector()->vec3<T> {
    vec3<T> v;
    for(auto &x : v) {
      x = f.integer<T>();
    }
    return v;
  }
  auto frame()->model_transform {
    model_transform t;
    for(auto &x : t.basis) {
      x = f.integer<int16_t>();
    }
    t.type = f.integer<uint8_t>();
    t.flags = f.integer<uint8_t>();
    t.translation = vector<int32_t>();
    return t;
  }
  void matches(model_transform const &t) {
    auto e = frame();
    if(t.basis != e.basis || t.type != e.type || t.flags != e.flags || t.translation != e.translation) {
      f.fail(where + " transform");
    }
  }
  auto random()->random_state {
    random_state::state s;
    for(auto &x : s.words) {
      x = f.integer<uint16_t>();
    }
    s.first = f.integer<uint8_t>();
    s.second = f.integer<uint8_t>();
    return random_state{s};
  }
};
} // namespace earthsiege2::fixture

#include "render/beam_renderer.h"
#include <iostream>
using namespace earthsiege2;
int main(int argc, char **argv) {
  try {
    if(argc != 2)
      throw std::runtime_error{"expected native ribbon fixture"};
    auto data = read_file(argv[1]);
    binary_reader f{data};
    f.take(8);
    auto count = f.integer<uint32_t>();
    size_t drawn{};
    for(size_t i = 0; i < count; ++i) {
      vec3<int32_t> a, b;
      for(auto &v : a)
        v = f.integer<int32_t>();
      for(auto &v : b)
        v = f.integer<int32_t>();
      auto width = f.integer<int32_t>();
      camera_projection p;
      p.perspective_shift = f.integer<int32_t>();
      p.near_distance = f.integer<int32_t>();
      p.orthographic_divisor = f.integer<int32_t>();
      for(auto &v : p.centre)
        v = f.integer<int32_t>();
      bool visible = f.integer<uint8_t>();
      std::vector<std::array<int32_t, 4>> expected;
      if(visible)
        for(int n = 0; n < 4; ++n) {
          std::array<int32_t, 4> v;
          for(auto &x : v)
            x = f.integer<int32_t>();
          expected.push_back(v);
        }
      auto actual = beam_ribbon(a, b, int16_t(width), p, {13, 37, 25, 68, 0, false});
      if(actual.size() != expected.size())
        throw std::runtime_error{"visibility case " + std::to_string(i)};
      for(size_t k = 0; k < actual.size(); ++k) {
        auto const &v = actual[k];
        std::array<int32_t, 4> got{v[0], v[1], v[3], v[4]};
        if(got != expected[k]) {
          std::cerr << "case " << i << " corner " << k << " got ";
          for(auto x : got)
            std::cerr << x << ' ';
          std::cerr << " wanted ";
          for(auto x : expected[k])
            std::cerr << x << ' ';
          throw std::runtime_error{"ribbon mismatch"};
        }
      }
      drawn += visible;
    }
    f.require_end();
    std::cout << count << " original beam ribbons; " << drawn << " visible\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

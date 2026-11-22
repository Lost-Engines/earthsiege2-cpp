#include <cstdlib>
#include <iostream>
#include "render/effect_lighting.h"
#include "resources/resource_store.h"
using earthsiege2::binary_reader;
using earthsiege2::effect_light_source;
using earthsiege2::effect_lighting;
using earthsiege2::light;
using earthsiege2::light_kind;
using earthsiege2::read_file;
using earthsiege2::vec3;
namespace {
template <class T, size_t N> void read(binary_reader &f, std::array<T, N> &a) {
  for(auto &v : a) {
    v = f.integer<T>();
  }
}
void require(bool b, std::string const &s) {
  if(!b) {
    throw std::runtime_error{s};
  }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected light fixtures"};
    }
    auto data = read_file(argv[1]);
    binary_reader f{data};
    auto tag = f.take(8);
    require(std::string_view{reinterpret_cast<char const *>(tag.data()), 8} == "ES2EL001", "fixture tag");
    auto count = f.integer<uint32_t>();
    for(unsigned i{0}; i < count; ++i) {
      effect_lighting manager;
      std::array<effect_light_source, 3> sources{};
      for(size_t j{0}; j < sources.size(); ++j) {
        read(f, sources[j].position);
        sources[j].serial = j + 1;
      }
      auto steps = f.integer<uint8_t>();
      for(int step{0}; step < steps; ++step) {
        for(auto &s : sources) {
          s.intensity = f.integer<int16_t>();
        }
        vec3<int32_t> pos;
        read(f, pos);
        auto radius = f.integer<int32_t>();
        auto actual = manager.select(sources, pos, radius);
        std::vector<light> expected;
        for(auto const &s : sources) {
          if(f.integer<uint8_t>()) {
            light e{};
            e.kind = light_kind(f.integer<uint8_t>());
            e.intensity = f.integer<int32_t>();
            read(f, e.position);
            read(f, e.direction);
            e.attenuation = f.integer<int32_t>();
            e.scale = f.integer<int32_t>();
            expected.push_back(e);
          }
        }
        auto label = "case " + std::to_string(i) + " step " + std::to_string(step);
        require(actual.size() == expected.size(), label + " light count");
        for(size_t j{0}; j < actual.size(); ++j) {
          auto const &a{actual[j]};
          auto const &e{expected[j]};
          require(a.kind == e.kind && a.intensity == e.intensity, label + " light kind/intensity");
          if(e.kind == light_kind::directional) {
            require(a.direction == e.direction, label + " direction");
          } else {
            require(a.position == e.position && a.attenuation == e.attenuation && a.scale == e.scale,
                    label + " point falloff");
          }
        }
      }
    }
    f.require_end();
    std::cout << count * 4 << " original per-object light selections match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

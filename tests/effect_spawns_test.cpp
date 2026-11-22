#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/effect_motion.h"
using earthsiege2::binary_reader;
using earthsiege2::debris_group;
using earthsiege2::debris_launch;
using earthsiege2::debris_piece;
using earthsiege2::debris_state;
using earthsiege2::model_transform;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::rotation_transform;
using earthsiege2::throw_debris_group;
using earthsiege2::throw_weapon_debris;
using earthsiege2::vec3;
namespace {
template <class T, size_t N> void read(binary_reader &f, std::array<T, N> &a) {
  for(auto &v : a) {
    v = f.integer<T>();
  }
}
void require(bool v, std::string const &s) {
  if(!v) {
    throw std::runtime_error{s};
  }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected spawn fixtures"};
    }
    auto bytes = read_file(argv[1]);
    binary_reader f{bytes};
    auto tag = f.take(8);
    require(std::string_view{reinterpret_cast<char const *>(tag.data()), 8} == "ES2SP001", "fixture tag");
    auto count = f.integer<uint32_t>();
    for(unsigned i{0}; i < count; ++i) {
      std::string label = "case " + std::to_string(i);
      random_state random{int16_t(f.integer<uint16_t>())};
      debris_group group;
      group.pieces.resize(f.integer<int16_t>());
      group.throw_count = f.integer<int16_t>();
      auto capacity = f.integer<int16_t>();
      vec3<int16_t> angles;
      read(f, angles);
      debris_launch settings;
      settings.pitch_min = f.integer<int16_t>();
      auto frame = rotation_transform(angles);
      read(f, frame.translation);
      read(f, settings.carrier);
      settings.pitch_max = f.integer<int16_t>();
      settings.speed = f.integer<int16_t>();
      for(auto &p : group.pieces) {
        p.shape = f.integer<int16_t>();
        p.weight = f.integer<int16_t>();
        p.child_group = f.integer<int16_t>();
        p.death_effect = f.integer<int16_t>();
        p.orientation = f.integer<int16_t>();
        p.bearing = f.integer<int16_t>();
        p.mass = f.integer<int16_t>();
      }
      std::vector<debris_state> states;
      states.reserve(capacity);
      std::vector<int16_t> shapes;
      throw_debris_group(group, frame, settings, random, [&](debris_piece const &p)->debris_state * {
        if(states.size() == size_t(capacity)) {
          return nullptr;
        }
        shapes.push_back(p.shape);
        return &states.emplace_back();
      });
      auto size = f.integer<uint16_t>();
      require(size == states.size(), label + " count");
      for(size_t j{0}; j < size; ++j) {
        auto shape = f.integer<int16_t>();
        debris_state e;
        read(f, e.angles);
        read(f, e.velocity);
        read(f, e.position);
        e.spin = f.integer<int16_t>();
        e.child = f.integer<int16_t>();
        e.death_effect = f.integer<int16_t>();
        e.timer = f.integer<int32_t>();
        auto const &s{states[j]};
        require(shape == shapes[j] && s.angles == e.angles && s.velocity == e.velocity &&
                    s.position == e.position && s.spin == e.spin && s.child == e.child &&
                    s.death_effect == e.death_effect && s.timer == e.timer,
                label + " piece " + std::to_string(j));
      }
      for(auto word : random.snapshot().words) {
        require(word == f.integer<uint16_t>(), label + " RNG word");
      }
      require(random.snapshot().first == f.integer<uint8_t>() &&
                  random.snapshot().second == f.integer<uint8_t>(),
              label + " RNG position");
    }
    f.require_end();
    auto weapon_bytes = read_file(argv[2]);
    binary_reader w{weapon_bytes};
    w.take(8);
    auto weapon_count = w.integer<uint32_t>();
    for(unsigned i{0}; i < weapon_count; ++i) {
      auto label = "weapon " + std::to_string(i);
      random_state random{int16_t(w.integer<uint16_t>())};
      model_transform frame;
      read(w, frame.basis);
      frame.type = w.integer<uint8_t>();
      frame.flags = w.integer<uint8_t>();
      read(w, frame.translation);
      vec3<int32_t> aim;
      read(w, aim);
      auto pitch = w.integer<int16_t>();
      bool burst = w.integer<uint8_t>();
      bool allocated = w.integer<uint8_t>();
      auto count = w.integer<uint8_t>();
      require(count == unsigned(allocated), label + " allocation");
      if(allocated) {
        debris_state s;
        debris_state e;
        throw_weapon_debris(s, frame, aim, pitch, burst, random);
        require(w.integer<int16_t>() == 2, label + " root");
        read(w, e.angles);
        read(w, e.velocity);
        read(w, e.position);
        e.spin = w.integer<int16_t>();
        e.child = w.integer<int16_t>();
        e.death_effect = w.integer<int16_t>();
        e.timer = w.integer<int32_t>();
        require(s.angles == e.angles && s.velocity == e.velocity && s.position == e.position &&
                    s.spin == e.spin && s.child == e.child && s.death_effect == e.death_effect &&
                    s.timer == e.timer,
                label + " construction");
      }
      for(auto word : random.snapshot().words) {
        require(word == w.integer<uint16_t>(), label + " RNG word");
      }
      require(random.snapshot().first == w.integer<uint8_t>() &&
                  random.snapshot().second == w.integer<uint8_t>(),
              label + " RNG position");
    }
    w.require_end();
    std::cout << weapon_count << " original weapon destruction constructions match\n";
    std::cout << count << " original debris group constructions and random states match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

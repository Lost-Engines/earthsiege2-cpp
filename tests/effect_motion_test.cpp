#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/effect_motion.h"
using earthsiege2::binary_reader;
using earthsiege2::debris_state;
using earthsiege2::debris_world;
using earthsiege2::explosion_state;
using earthsiege2::fire_attachment;
using earthsiege2::fire_state;
using earthsiege2::launch_debris;
using earthsiege2::model_transform;
using earthsiege2::random_state;
using earthsiege2::read_explosion_catalog;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::resource_store;
using earthsiege2::rotation_transform;
using earthsiege2::shape_part;
using earthsiege2::tick_debris;
using earthsiege2::tick_explosion;
using earthsiege2::tick_fire;
using earthsiege2::vec3;
namespace {
template <class T, size_t N> void read(binary_reader &f, std::array<T, N> &a) {
  for(auto &v : a) {
    v = f.integer<T>();
  }
}
void require(bool v, std::string const &why) {
  if(!v) {
    throw std::runtime_error{why};
  }
}
struct world : debris_world {
  int floor{0};
  bool available{false};
  std::vector<std::array<int32_t, 8>> events;
  auto height(vec3<int32_t> const &p)->int32_t override {
    events.push_back({0, 0, p[0], p[1], p[2], 0, 0, 0});
    return floor;
  }
  auto effect_available()->bool override {
    return available;
  }
  void impact(int type, vec3<int32_t> const &p) override {
    events.push_back({1, type, p[0], p[1], p[2], 0, 0, 0});
  }
  void debris(int group, vec3<int32_t> const &p, int lo, int hi, int speed) override {
    events.push_back({2, group, p[0], p[1], p[2], lo, hi, speed});
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected data and effect fixtures"};
    }
    resource_store resources{argv[1]};
    auto data = read_file(argv[2]);
    binary_reader f{data};
    auto tag = f.take(8);
    require(std::string_view{reinterpret_cast<char const *>(tag.data()), 8} == "ES2FX001", "fixture tag");
    unsigned count = f.integer<uint32_t>();
    for(unsigned i{0}; i < count; ++i) {
      auto label = "case " + std::to_string(i);
      auto scale = f.integer<int16_t>(), mass = f.integer<int16_t>(), pitch = f.integer<int16_t>(),
           yaw = f.integer<int16_t>();
      vec3<int32_t> carrier;
      read(f, carrier);
      random_state random{int16_t(f.integer<uint16_t>())};
      debris_state launched;
      debris_state expected;
      launch_debris(launched, mass, pitch, yaw, scale, carrier, random);
      read(f, expected.angles);
      read(f, expected.velocity);
      expected.spin = f.integer<int16_t>();
      require(launched.angles == expected.angles && launched.velocity == expected.velocity &&
                  launched.spin == expected.spin,
              label + " launch");
      for(auto word : random.snapshot().words) {
        require(word == f.integer<uint16_t>(), label + " RNG word");
      }
      require(random.snapshot().first == f.integer<uint8_t>(), label + " RNG first");
      require(random.snapshot().second == f.integer<uint8_t>(), label + " RNG second");
      debris_state s;
      read(f, s.angles);
      read(f, s.velocity);
      read(f, s.position);
      s.spin = f.integer<int16_t>();
      auto delta = f.integer<int16_t>();
      auto theatre = f.integer<int16_t>();
      s.radius = f.integer<int16_t>();
      world environment;
      environment.floor = f.integer<int16_t>();
      s.timer = f.integer<int32_t>();
      s.child = f.integer<int16_t>();
      s.death_effect = f.integer<int16_t>();
      int detail = f.integer<int16_t>();
      environment.available = f.integer<uint8_t>();
      bool done = tick_debris(s, delta, theatre == 4, detail, environment);
      read(f, expected.angles);
      read(f, expected.velocity);
      read(f, expected.position);
      expected.timer = f.integer<int32_t>();
      require(done == bool(f.integer<uint8_t>()) && s.angles == expected.angles &&
                  s.velocity == expected.velocity && s.position == expected.position &&
                  s.timer == expected.timer,
              label + " debris motion");
      auto events = f.integer<uint16_t>();
      require(events == environment.events.size(), label + " event count");
      for(auto const &actual : environment.events) {
        std::array<int32_t, 8> wanted;
        read(f, wanted);
        require(actual == wanted, label + " debris event");
      }
      fire_state fire;
      fire.frame = f.integer<int16_t>();
      fire.timer = f.integer<int16_t>();
      fire.loops = f.integer<int16_t>();
      int frames = f.integer<int16_t>();
      delta = f.integer<int16_t>();
      fire_attachment a;
      a.cluster = f.integer<int16_t>();
      a.origin = f.integer<uint8_t>();
      read(f, a.local);
      vec3<int16_t> angles;
      read(f, angles);
      a.owner = rotation_transform(angles);
      read(f, a.owner.translation);
      vec3<int32_t> camera;
      read(f, camera);
      int32_t closest = f.integer<int32_t>();
      model_transform bone;
      read(f, bone.basis);
      bone.type = f.integer<uint8_t>();
      bone.flags = f.integer<uint8_t>();
      read(f, bone.translation);
      if(f.integer<uint8_t>()) {
        a.bone = bone;
      }
      auto outcome = tick_fire(fire, frames, delta, a, camera, closest);
      fire_state wanted;
      wanted.frame = f.integer<int16_t>();
      wanted.timer = f.integer<int16_t>();
      wanted.loops = f.integer<int16_t>();
      read(f, wanted.position);
      auto finished = bool(f.integer<uint8_t>());
      auto distance = f.integer<int32_t>();
      auto sound = bool(f.integer<uint8_t>());
      require(fire.frame == wanted.frame && fire.timer == wanted.timer && fire.loops == wanted.loops &&
                  fire.position == wanted.position && outcome.finished == finished && closest == distance &&
                  outcome.move_sound == sound,
              label + " fire");
    }
    auto cycles = f.integer<uint32_t>();
    for(unsigned i{0}; i < cycles; ++i) {
      bool low = f.integer<uint8_t>();
      int type = f.integer<uint8_t>();
      auto delta = f.integer<int16_t>(), frames = f.integer<int16_t>(), interval = f.integer<int16_t>(),
           sequence = f.integer<int16_t>();
      std::string name = low ? "explos2" : "explos";
      auto catalog = read_explosion_catalog(resources.read("dat/" + name + ".dat"));
      auto model = read_model(resources.read("dts/" + name + ".dts"));
      auto const &record{catalog.types.at(type)};
      auto const &shape{catalog.shapes.at(record.shape)};
      require(record.interval == interval && shape.sequence == sequence &&
                  std::get<shape_part>(model.roots.at(record.shape).content).cell_frame_counts.at(sequence) ==
                      frames,
              "explosion table");
      explosion_state s{0, interval};
      for(int j{0}; j < frames; ++j) {
        bool done = tick_explosion(s, sequence, frames, interval, delta);
        auto frame = f.integer<int16_t>();
        auto timer = f.integer<int16_t>();
        auto ended = bool(f.integer<uint8_t>());
        require(s.frame == frame && s.timer == timer && done == ended, "explosion tick");
      }
    }
    f.require_end();
    std::cout << count << " original debris launches, " << count << " debris updates, " << count
              << " fire updates and " << cycles << " explosion lifecycles match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

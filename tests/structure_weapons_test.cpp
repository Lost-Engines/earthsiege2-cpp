#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/fixed_math.h"
#include "simulation/structure_weapons.h"
using earthsiege2::binary_reader;
using earthsiege2::model_transform;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::rotation_transform;
using earthsiege2::shot_kind;
using earthsiege2::shot_request;
using earthsiege2::structure_target;
using earthsiege2::structure_weapon_world;
using earthsiege2::tick_tower;
using earthsiege2::tick_transport;
using earthsiege2::tower_context;
using earthsiege2::tower_state;
using earthsiege2::transport_context;
using earthsiege2::transport_state;
using earthsiege2::transport_weapon;
using earthsiege2::vec3;
using earthsiege2::wrap_word;
namespace {
using words = std::vector<int32_t>;
void require(bool value, std::string const &message) {
  if(!value) {
    throw std::runtime_error{message};
  }
}
auto integer(binary_reader &f)->int32_t {
  return f.integer<int32_t>();
}
template <class T, size_t N> void read(binary_reader &f, std::array<T, N> &v) {
  for(auto &x : v) {
    x = T(integer(f));
  }
}
auto read_words(binary_reader &f, size_t count)->words {
  words v(count);
  for(auto &x : v) {
    x = integer(f);
  }
  return v;
}
auto tower(binary_reader &f)->tower_state {
  tower_state s;
  s.target = integer(f);
  s.retarget = integer(f);
  s.window = integer(f);
  s.refire = integer(f);
  s.flash_timer = integer(f);
  s.open = integer(f);
  s.cell = integer(f);
  read(f, s.angles);
  read(f, s.rates);
  return s;
}
auto pack(tower_state const &s)->words {
  return {s.target, s.retarget, s.window, s.refire, s.flash_timer, s.open,
          s.cell, s.angles[0], s.angles[1], s.rates[0], s.rates[1]};
}
auto transport(binary_reader &f)->transport_state {
  transport_state s;
  s.disarmed = integer(f);
  for(auto &z : s.stations) {
    z.retarget = integer(f);
    z.target = integer(f);
    for(auto &q : z.slots) {
      q.refire = integer(f);
      q.window = integer(f);
      q.open = integer(f);
    }
  }
  return s;
}
auto pack(transport_state const &s)->words {
  words r{int(s.disarmed)};
  for(auto const &z : s.stations) {
    r.push_back(z.retarget);
    r.push_back(z.target);
    for(auto const &q : z.slots) {
      r.insert(r.end(), {q.refire, q.window, q.open});
    }
  }
  return r;
}
void same(words const &a, words const &b, std::string const &label) {
  if(a == b) {
    return;
  }
  std::cerr << label << "\nactual:";
  for(auto x : a) {
    std::cerr << ' ' << x;
  }
  std::cerr << "\nexpected:";
  for(auto x : b) {
    std::cerr << ' ' << x;
  }
  std::cerr << '\n';
  throw std::runtime_error{label};
}
struct world : structure_weapon_world {
  std::vector<structure_target> objects;
  words holders;
  bool changed{false};
  bool transport{false};
  int selected{-1};
  int candidate{-1};
  std::array<int, 3> candidates{};
  int16_t heading{0};
  model_transform bone;
  std::vector<words> events;
  void read_objects(binary_reader &f) {
    objects.resize(integer(f));
    holders.resize(objects.size());
    for(size_t i{0}; i < objects.size(); ++i) {
      auto &o{objects[i]};
      read(f, o.position);
      read(f, o.aim);
      o.speed = integer(f);
      o.heading = integer(f);
      holders[i] = integer(f);
    }
  }
  auto acquire(int16_t mask, int16_t cone, int16_t angle)->int override {
    words e{2, mask, cone};
    if(transport) {
      e.push_back(angle);
    }
    events.push_back(e);
    if(!transport) {
      return candidate;
    }
    for(size_t i{0}; i < 3; ++i) {
      if(wrap_word(heading + 0x1555 + int(i) * 0x5554) == angle) {
        return candidates[i];
      }
    }
    throw std::runtime_error{"unknown transport station"};
  }
  auto target(int id)->structure_target override {
    return objects.at(id);
  }
  void select(int id) override {
    if(id == selected) {
      return;
    }
    if(selected >= 0) {
      --holders.at(selected);
    }
    selected = id;
    if(id >= 0) {
      ++holders.at(id);
    }
    changed = true;
  }
  void seek(int seq, uint16_t fraction) override {
    events.push_back({0, seq, fraction});
  }
  void pose() override {
    events.push_back({1, 100});
  }
  auto turret_frame()->model_transform override {
    return bone;
  }
  void fire(shot_request const &s, int target) override {
    auto const &p{s.frame.translation};
    auto const &a{s.angles};
    if(s.kind == shot_kind::beam) {
      words e{5, s.subtype};
      e.insert(e.end(), s.frame.basis.begin(), s.frame.basis.end());
      e.insert(e.end(), {s.frame.type, s.frame.flags, p[0], p[1], p[2], s.range, s.power});
      events.push_back(e);
    } else {
      words e{s.kind == shot_kind::rocket ? 4 : 3, s.subtype, p[0], p[1], p[2], a[0], a[1], a[2]};
      if(s.kind == shot_kind::rocket) {
        e.push_back(s.speed);
        if(transport) {
          e.push_back(target);
          changed = true;
        }
      }
      events.push_back(e);
    }
  }
  void check(binary_reader &f, random_state const &random, std::string const &label) {
    same(holders, read_words(f, holders.size()), label + " holders");
    require(changed == bool(integer(f)), label + " target change");
    auto count = integer(f);
    require(size_t(count) == events.size(), label + " event count");
    for(int i{0}; i < count; ++i) {
      same(events[i], read_words(f, integer(f)), label + " event " + std::to_string(i));
    }
    for(auto word : random.snapshot().words) {
      require(word == f.integer<uint16_t>(), label + " RNG word");
    }
    require(random.snapshot().first == f.integer<uint8_t>() &&
                random.snapshot().second == f.integer<uint8_t>(),
            label + " RNG position");
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    require(argc == 2, "expected fixture path");
    auto data = read_file(argv[1]);
    binary_reader f{data};
    f.take(8);
    auto tower_count = integer(f);
    for(int i{0}; i < tower_count; ++i) {
      std::string label = "tower " + std::to_string(i);
      random_state random{int16_t(integer(f))};
      world w;
      tower_context c;
      vec3<int16_t> angle;
      read(f, angle);
      c.world = rotation_transform(angle);
      c.heading = angle[2];
      read(f, c.world.translation);
      read(f, angle);
      w.bone = rotation_transform(angle);
      read(f, w.bone.translation);
      bool dead = integer(f);
      c.armament = integer(f);
      c.projectile_speed = integer(f);
      c.cells = integer(f);
      c.flash_interval = integer(f);
      c.delta = integer(f);
      w.candidate = integer(f);
      auto s = tower(f);
      w.selected = s.target;
      w.read_objects(f);
      if(!dead) {
        tick_tower(s, c, random, w);
      }
      same(pack(s), pack(tower(f)), label + " state");
      w.check(f, random, label);
    }
    std::array<transport_weapon, 3> weapons;
    for(auto &w : weapons) {
      w.pitch = integer(f);
      w.yaw = integer(f);
      w.range = integer(f);
      read(f, w.offset);
      w.refire = integer(f);
    }
    auto range = integer(f);
    auto power = integer(f);
    auto transport_count = integer(f);
    for(int i{0}; i < transport_count; ++i) {
      std::string label = "transport " + std::to_string(i);
      random_state random{int16_t(integer(f))};
      world w;
      w.transport = true;
      std::array<int16_t, 7> damage;
      std::array<int16_t, 7> maxima;
      transport_context c{{}, {}, damage, maxima, weapons, range, int16_t(power), 0};
      read(f, c.position);
      read(f, c.angles);
      w.heading = c.angles[2];
      bool dead = integer(f);
      c.delta = integer(f);
      read(f, damage);
      read(f, maxima);
      read(f, w.candidates);
      auto s = transport(f);
      w.read_objects(f);
      if(!dead) {
        tick_transport(s, c, random, w);
      }
      same(pack(s), pack(transport(f)), label + " state");
      w.check(f, random, label);
    }
    f.require_end();
    std::cout << tower_count << " tower and " << transport_count << " transport original ticks match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

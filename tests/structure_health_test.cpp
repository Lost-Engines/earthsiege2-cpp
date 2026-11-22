#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/structure_health.h"
#include "support/native_fixture.h"
namespace fixture = earthsiege2::fixture;
using earthsiege2::binary_reader;
using earthsiege2::damage_structure;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_structure_types;
using earthsiege2::resource_store;
using earthsiege2::structure_effects;
using earthsiege2::structure_health;
using earthsiege2::structure_part_state;
using earthsiege2::structure_type;
using earthsiege2::tick_structure;
using earthsiege2::vec3;
namespace {
struct events : structure_effects {
  bool player{false};
  bool selected{false};
  bool action{false};
  bool available{false};
  std::vector<int> calls;
  void neutralised(int owner, bool was_dead) override {
    if(owner >= 0 && player && selected) {
      calls.insert(calls.end(), {0, 46});
    }
    if(owner >= 0) {
      calls.insert(calls.end(), {1, was_dead});
    }
    calls.insert(calls.end(), {2, 1});
    if(action) {
      calls.push_back(3);
    }
  }
  auto effect_available()->bool override {
    return available;
  }
  void explosion(int type, vec3<int32_t> const &p) override {
    calls.insert(calls.end(), {5, type, p[0], p[1], p[2]});
  }
  void debris(size_t i) override {
    calls.insert(calls.end(), {6, int(i)});
  }
  void fire(int shape, vec3<int16_t> const &p) override {
    calls.insert(calls.end(), {4, shape, p[0], p[1], p[2]});
  }
  void pose(int rate) override {
    calls.insert(calls.end(), {7, rate});
  }
};
auto part(binary_reader &f)->structure_part_state {
  structure_part_state p;
  p.damage = f.integer<int16_t>();
  p.timer = f.integer<int16_t>();
  p.stages = f.integer<int16_t>();
  p.owner = f.integer<uint8_t>() ? 1 : -1;
  return p;
}
void check(fixture::native_capture &c, structure_health const &s, structure_type const &t,
           std::span<uint16_t const> cells, events const &e, random_state const &random) {
  auto &f{c.f};
  for(auto const &p : s.parts) {
    auto expected = part(f);
    c.check(p.damage, expected.damage, "damage");
    c.check(p.timer, expected.timer, "timer");
    c.check(p.stages, expected.stages, "stages");
    c.check(p.owner, expected.owner, "owner");
  }
  for(auto v : s.active) {
    c.check(v, f.integer<int16_t>(), "active");
  }
  for(auto v : cells) {
    c.check(v, f.integer<uint16_t>(), "cells");
  }
  for(bool v : {s.dead, s.radar, s.hidden, s.hulk, s.every_part_gone(t)}) {
    c.check(v, bool(f.integer<uint8_t>()), "flag");
  }
  for(auto v : s.position) {
    c.check(v, f.integer<int32_t>(), "position");
  }
  c.check(s.timer, f.integer<int16_t>(), "idle timer");
  c.check(s.fraction(t), f.integer<int32_t>(), "fraction");
  auto count = f.integer<uint16_t>();
  std::vector<int> expected;
  for(size_t i{0}; i < count; ++i) {
    int kind = f.integer<uint8_t>();
    expected.push_back(kind);
    if(kind == 0 || kind == 6 || kind == 7) {
      expected.push_back(f.integer<int16_t>());
    } else if(kind == 1 || kind == 2) {
      expected.push_back(f.integer<uint8_t>());
    } else if(kind == 4) {
      for(int j{0}; j < 4; ++j) {
        expected.push_back(f.integer<int16_t>());
      }
    } else if(kind == 5) {
      expected.push_back(f.integer<int16_t>());
      for(int j{0}; j < 3; ++j) {
        expected.push_back(f.integer<int32_t>());
      }
    }
  }
  if(e.calls != expected) {
    throw std::runtime_error{"structure ordered effects differ"};
  }
  fixture::random_matches(f, random);
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and structure fixture"};
    }
    resource_store resources{argv[1]};
    auto types = read_structure_types(resources.read("dat/bases.dat"));
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "structure health"};
    f.take(8);
    auto types_count = f.integer<uint16_t>();
    size_t damage{0};
    size_t ticks{0};
    for(size_t ti{0}; ti < types_count; ++ti) {
      auto id = f.integer<uint16_t>();
      auto cases = f.integer<uint16_t>();
      auto const &t{types.at(id)};
      for(size_t i{0}; i < cases; ++i) {
        fixture::native_capture c{f, "structure " + std::to_string(id) + " case " + std::to_string(i)};
        structure_health s{t};
        vec3<int16_t> angles;
        for(auto &v : angles) {
          v = f.integer<int16_t>();
        }
        for(auto &v : s.position) {
          v = f.integer<int32_t>();
        }
        s.timer = f.integer<int16_t>();
        s.dead = f.integer<uint8_t>();
        s.radar = f.integer<uint8_t>();
        events e;
        e.player = f.integer<uint8_t>();
        e.selected = f.integer<uint8_t>();
        e.action = f.integer<uint8_t>();
        int detail = f.integer<uint8_t>();
        e.available = f.integer<uint8_t>();
        auto delta = f.integer<int16_t>();
        auto index = f.integer<int16_t>();
        auto amount = f.integer<int16_t>();
        int owner = f.integer<uint8_t>() ? 1 : -1;
        for(auto &p : s.parts) {
          p = part(f);
        }
        for(auto &v : s.active) {
          v = f.integer<int16_t>();
        }
        std::array<uint16_t, 16> cells;
        std::array<uint16_t, 16> counts;
        for(auto &v : cells) {
          v = f.integer<uint16_t>();
        }
        counts.fill(2);
        auto random = c.random();
        damage_structure(s, t, index, amount, owner, random, e);
        check(c, s, t, cells, e, random);
        ++damage;
        auto steps = f.integer<uint16_t>();
        for(size_t j{0}; j < steps; ++j) {
          e.calls.clear();
          tick_structure(s, t, cells, counts, angles, delta, detail, random, e);
          check(c, s, t, cells, e, random);
          ++ticks;
        }
      }
    }
    f.require_end();
    std::cout << damage << " original structure hits and " << ticks << " collapse/idle ticks match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

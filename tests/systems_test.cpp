#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/systems.h"
#include "support/combat_fixture.h"
namespace fixture = earthsiege2::fixture;
using earthsiege2::binary_reader;
using earthsiege2::make_weapon;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_projectile_types;
using earthsiege2::read_weapon_templates;
using earthsiege2::resource_store;
using earthsiege2::shield_state;
using earthsiege2::systems_context;
using earthsiege2::systems_state;
using earthsiege2::systems_world;
using earthsiege2::tick_power_and_locks;
using earthsiege2::weapon_state;
namespace {
struct world final : systems_world {
  bool clear{false};
  std::vector<std::array<int, 2>> rays;
  std::vector<int> tones;
  auto line_of_sight(int from, int to)->bool override {
    rays.push_back({from, to});
    return clear;
  }
  void tone(int id) override {
    tones.push_back(id);
  }
};
void shield(binary_reader &f, shield_state &s) {
  for(auto *p : {&s.front, &s.rear, &s.balance, &s.capacity, &s.original}) {
    *p = f.integer<int16_t>();
  }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original systems fixture"};
    }
    resource_store resources{argv[1]};
    auto types = read_weapon_templates(resources.read("dat/weapons.dat"));
    auto projectiles = read_projectile_types(resources.read("dat/proj.dat"));
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "systems"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2SYS01") {
      f.fail("magic");
    }
    auto count = f.integer<uint16_t>();
    size_t ticks{0};
    size_t rays{0};
    size_t tones{0};
    for(size_t case_id{0}; case_id < count; ++case_id) {
      random_state random{f.integer<int16_t>()};
      std::vector<weapon_state> mounts;
      auto n = f.integer<uint8_t>();
      for(size_t i{0}; i < n; ++i) {
        auto id = f.integer<int16_t>();
        auto sub = f.integer<int16_t>();
        auto m = make_weapon(id, sub, types, projectiles);
        for(auto *p : {&m.destroyed, &m.recent, &m.next_recent, &m.charging}) {
          *p = f.integer<uint8_t>();
        }
        for(auto *p : {&m.refire, &m.rounds, &m.target, &m.charge}) {
          *p = f.integer<int16_t>();
        }
        m.rate = f.integer<int32_t>();
        mounts.push_back(m);
      }
      auto a = fixture::combat_unit(f);
      auto b = fixture::combat_unit(f);
      systems_state s;
      s.pool = f.integer<int16_t>();
      s.reactor = f.integer<int16_t>();
      s.selected = f.integer<int16_t>();
      shield(f, s.shield);
      for(auto &v : s.timers) {
        v = f.integer<int16_t>();
      }
      s.ecm_timer = f.integer<int16_t>();
      for(auto *p : {&s.spoofed, &s.changed, &s.tone_seen, &s.tone_phase}) {
        *p = f.integer<uint8_t>();
      }
      systems_context c;
      for(auto *p : {&c.player, &c.flyer, &c.active, &c.unlimited, &c.own_jammer_pod, &c.own_jammer_button,
                     &c.target_active, &c.target_jammer}) {
        *p = f.integer<uint8_t>();
      }
      bool target = f.integer<uint8_t>();
      world w;
      w.clear = f.integer<uint8_t>();
      auto damage = f.integer<int16_t>();
      if(damage != -1) {
        c.targeting_damage = damage;
      }
      auto frames = f.integer<uint16_t>();
      for(size_t frame{0}; frame < frames; ++frame) {
        auto delta = f.integer<int16_t>();
        auto clock = f.integer<int32_t>();
        w.rays.clear();
        w.tones.clear();
        tick_power_and_locks(mounts, projectiles, s, c, a, target ? &b : nullptr, delta, clock, random, w);
        auto prefix = "case " + std::to_string(case_id) + " frame " + std::to_string(frame) + " ";
        auto check{[&](int got, int expected, std::string const &name){
          if(got != expected) {
            f.fail(prefix + name + ": got " + std::to_string(got) + " expected " + std::to_string(expected));
          }
        }};
        check(s.pool, f.integer<int16_t>(), "pool");
        shield_state expected;
        shield(f, expected);
        if(s.shield != expected) {
          f.fail(prefix + "shield");
        }
        for(auto v : s.timers) {
          check(v, f.integer<int16_t>(), "timer");
        }
        check(s.ecm_timer, f.integer<int16_t>(), "ECM timer");
        for(auto v : {s.spoofed, s.changed, s.lamp, s.own_jammer, s.tone_seen, s.tone_phase}) {
          check(v, f.integer<uint8_t>(), "flag");
        }
        for(auto v : s.locks) {
          check(v, f.integer<int16_t>(), "lock");
        }
        auto tone_count = f.integer<uint8_t>();
        check(int(w.tones.size()), tone_count, "tone count");
        for(auto v : w.tones) {
          check(v, f.integer<int16_t>(), "tone");
        }
        for(size_t i{0}; i < mounts.size(); ++i) {
          auto const &m{mounts[i]};
          if(m.id == 0 || m.id == 27) {
            continue;
          }
          auto charge = f.integer<int16_t>();
          if(charge != -32768) {
            check(m.charge, charge, "charge " + std::to_string(i));
          }
          check(m.refire, f.integer<int16_t>(), "refire " + std::to_string(i));
          check(m.recent, f.integer<uint8_t>(), "recent " + std::to_string(i));
          check(m.charging, f.integer<uint8_t>(), "charging " + std::to_string(i));
        }
        auto ray_count = f.integer<uint8_t>();
        check(int(w.rays.size()), ray_count, "LOS count");
        for(auto pair : w.rays) {
          for(auto v : pair) {
            check(v, f.integer<int16_t>(), "LOS endpoint");
          }
        }
        fixture::random_matches(f, random);
        ++ticks;
        rays += ray_count;
        tones += tone_count;
      }
    }
    f.require_end();
    std::cout << ticks << " original systems ticks, " << rays << " LOS queries and " << tones
              << " tone requests match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

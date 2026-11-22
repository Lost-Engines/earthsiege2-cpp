#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/weapons.h"
#include "support/combat_fixture.h"
using earthsiege2::ammunition_kind;
using earthsiege2::ammunition_weapon;
using earthsiege2::binary_reader;
using earthsiege2::charge_weapon;
using earthsiege2::choose_weapon;
using earthsiege2::equipment_pod;
using earthsiege2::make_weapon;
using earthsiege2::projectile_type;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_projectile_types;
using earthsiege2::read_weapon_templates;
using earthsiege2::resource_store;
using earthsiege2::weapon_choice_context;
using earthsiege2::weapon_condition;
using earthsiege2::weapon_in_range;
using earthsiege2::weapon_ready;
using earthsiege2::weapon_score;
using earthsiege2::weapon_spent;
using earthsiege2::weapon_state;
using earthsiege2::weapon_template;
namespace {
auto weapon(binary_reader &f, std::span<weapon_template const> types,
            std::span<projectile_type const> projectiles)->weapon_state {
  auto id = f.integer<int16_t>();
  auto sub = f.integer<int16_t>();
  auto s = make_weapon(id, sub, types, projectiles);
  s.destroyed = f.integer<uint8_t>();
  s.recent = f.integer<uint8_t>();
  s.next_recent = f.integer<uint8_t>();
  for(auto *x : {&s.refire, &s.rounds, &s.target, &s.charge}) {
    *x = f.integer<int16_t>();
  }
  s.rate = f.integer<int32_t>();
  return s;
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original weapon fixture"};
    }
    resource_store resources{argv[1]};
    auto types = read_weapon_templates(resources.read("dat/weapons.dat"));
    auto projectiles = read_projectile_types(resources.read("dat/proj.dat"));
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "weapons"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2WPN01") {
      f.fail("magic");
    }
    auto constructors = f.integer<uint16_t>();
    size_t ranges{0};
    for(size_t i{0}; i < constructors; ++i) {
      auto id = f.integer<int16_t>();
      auto sub = f.integer<int16_t>();
      bool exists = f.integer<uint8_t>();
      auto projectile = f.integer<int16_t>();
      auto s = make_weapon(id, sub, types, projectiles);
      if(exists != (id != 0 && id != 27) || s.projectile != projectile) {
        f.fail("constructor " + std::to_string(i));
      }
      if(exists && !equipment_pod(id)) {
        if(ammunition_weapon(id)) {
          auto rounds = f.integer<int32_t>();
          auto remaining = f.integer<int32_t>();
          if(s.rounds != rounds || s.remaining_ammo != remaining) {
            f.fail("ammunition constructor");
          }
        } else {
          auto target = f.integer<int32_t>();
          auto charge = f.integer<int32_t>();
          auto rate = f.integer<int32_t>();
          if(s.target != target || s.charge != charge || s.rate != rate) {
            f.fail("energy constructor");
          }
        }
      }
      auto count = f.integer<uint8_t>();
      for(size_t j{0}; j < count; ++j) {
        auto distance = f.integer<int32_t>();
        bool hit = f.integer<uint8_t>();
        if(weapon_in_range(types[id], distance) != hit) {
          f.fail("range " + std::to_string(i));
        }
        ++ranges;
      }
    }
    auto readiness = f.integer<uint16_t>();
    for(size_t i{0}; i < readiness; ++i) {
      auto s = weapon(f, types, projectiles);
      bool ready = f.integer<uint8_t>();
      bool spent = f.integer<uint8_t>();
      auto ammo = f.integer<int16_t>();
      auto rounds = f.integer<int16_t>();
      auto kind = ammunition_kind(s, projectiles);
      if(weapon_ready(s, types[s.id]) != ready || weapon_spent(s) != spent || kind != ammo ||
         (kind == 5 ? 0 : s.rounds) != rounds) {
        f.fail("readiness " + std::to_string(i));
      }
    }
    auto charges = f.integer<uint16_t>();
    for(size_t i{0}; i < charges; ++i) {
      auto s = weapon(f, types, projectiles);
      auto pool = f.integer<int16_t>();
      bool drain = f.integer<uint8_t>();
      auto delta = f.integer<int16_t>();
      auto left = f.integer<int16_t>();
      auto refire = f.integer<int16_t>();
      bool recent = f.integer<uint8_t>();
      auto charge = f.integer<int16_t>();
      auto result = charge_weapon(s, pool, drain, delta);
      if(result != left || s.refire != refire || s.recent != recent || s.charge != charge) {
        f.fail("charge " + std::to_string(i));
      }
    }
    auto choices = f.integer<uint16_t>();
    size_t scores{0};
    for(size_t i{0}; i < choices; ++i) {
      random_state random{f.integer<int16_t>()};
      auto n = f.integer<uint8_t>();
      std::vector<weapon_state> states;
      for(size_t j{0}; j < n; ++j) {
        states.push_back(weapon(f, types, projectiles));
      }
      weapon_choice_context c;
      c.range = f.integer<int32_t>();
      for(auto &x : c.locks) {
        x = f.integer<uint8_t>();
      }
      for(auto *x : {&c.fear, &c.front_shield, &c.silence, &c.target_kind, &c.poll}) {
        *x = f.integer<int16_t>();
      }
      c.radar = f.integer<uint8_t>();
      f.integer<int16_t>();
      auto slot = f.integer<int16_t>();
      bool radar = f.integer<uint8_t>();
      bool unarmed = f.integer<uint8_t>();
      auto poll = f.integer<int16_t>();
      std::vector<weapon_score> expected(f.integer<uint16_t>());
      for(auto &s : expected) {
        s.slot = f.integer<uint16_t>();
        s.score = f.integer<int32_t>();
      }
      auto result = choose_weapon(states, types, projectiles, c, random);
      if((result.slot ? int(*result.slot) : -1) != slot || result.scores != expected || c.radar != radar ||
         c.unarmed != unarmed || c.poll != poll) {
        f.fail("AI weapon choice " + std::to_string(i));
      }
      earthsiege2::fixture::random_matches(f, random);
      scores += expected.size();
    }
    auto conditions = f.integer<uint16_t>();
    for(size_t i{0}; i < conditions; ++i) {
      auto id = f.integer<int16_t>(), sub = f.integer<int16_t>(), seed = f.integer<int16_t>(),
           before = f.integer<int16_t>(), after = f.integer<int16_t>();
      auto s = make_weapon(id, sub, types, projectiles);
      s.destroyed = f.integer<uint8_t>();
      s.rounds = f.integer<int16_t>();
      s.model_present = true;
      s.rate = 17;
      s.refire_scale = 900;
      s.cached_damage = 77;
      bool dead = f.integer<uint8_t>();
      bool model = f.integer<uint8_t>();
      auto destroyed = f.integer<int16_t>();
      auto rate = f.integer<int32_t>();
      auto scale = f.integer<int16_t>();
      auto cached = f.integer<int16_t>();
      random_state random{seed};
      bool result = weapon_condition(s, s.projectile < 0 ? nullptr : &projectiles.at(s.projectile), before,
                                     after, random);
      if(result != bool(destroyed) || s.destroyed != dead || s.model_present != model || s.rate != rate ||
         s.refire_scale != scale || s.cached_damage != cached) {
        f.fail("condition " + std::to_string(i));
      }
      earthsiege2::fixture::random_matches(f, random);
    }
    f.require_end();
    std::cout << constructors << " original weapon constructors, " << ranges << " ranges, " << readiness
              << " readiness cases, " << charges << " capacitor turns, " << choices << " choices (" << scores
              << " scores) and " << conditions << " condition updates match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

#include <cstdlib>
#include <iostream>
#include "simulation/tactics.h"
#include "support/combat_fixture.h"
using earthsiege2::binary_reader;
using earthsiege2::combat_tactic;
using earthsiege2::combatant;
using earthsiege2::finish_combat;
using earthsiege2::read_file;
using earthsiege2::steering_command;
using earthsiege2::tactical_geometry;
using earthsiege2::tactical_state;
using earthsiege2::tactical_unit;
using earthsiege2::think_combat;
namespace {
auto unit(binary_reader &f)->tactical_unit {
  tactical_unit a;
  static_cast<combatant &>(a) = earthsiege2::fixture::combat_unit(f);
  for(auto *x : {&a.standing, &a.required_tier, &a.tier, &a.armament}) {
    *x = f.integer<int16_t>();
  }
  a.standing_target = f.integer<int16_t>();
  a.recent_damage = f.integer<int32_t>();
  return a;
}
auto state(binary_reader &f)->tactical_state {
  return {f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>(),
          bool(f.integer<uint8_t>())};
}
auto geometry(binary_reader &f)->tactical_geometry {
  tactical_geometry g;
  for(auto *x : {&g.bearing, &g.error, &g.absolute, &g.aspect, &g.absolute_aspect}) {
    *x = f.integer<int16_t>();
  }
  g.range = f.integer<int32_t>();
  g.approach = f.integer<int16_t>();
  g.near = f.integer<int32_t>();
  g.far = f.integer<int32_t>();
  return g;
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original tactical fixture"};
    }
    auto raw = read_file(argv[1]);
    binary_reader f{raw, "tactics"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2TAC02") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    for(uint32_t i{0}; i < count; ++i) {
      auto kind = combat_tactic(f.integer<uint8_t>());
      auto a = unit(f);
      auto b = unit(f);
      auto s = state(f);
      auto delta = f.integer<int16_t>();
      auto effect = f.integer<uint8_t>();
      auto result = think_combat(kind, a, b, s, delta);
      switch(effect) {
      case 1:
        b.destroyed = true;
        break;
      case 2:
        b.immobile = true;
        break;
      case 3:
        b.unarmed = true;
        break;
      case 4:
        a.unarmed = true;
        break;
      default:
        break;
      }
      auto completed = finish_combat(kind, a, b, result.after.range);
      auto before = geometry(f);
      auto after = geometry(f);
      steering_command command{f.integer<int16_t>(), f.integer<int16_t>(), f.integer<int16_t>()};
      bool done = f.integer<uint8_t>();
      auto standing = f.integer<int16_t>();
      auto expected = state(f);
      if(result.before != before || result.after != after || result.movement != command ||
         completed != done || a.standing != standing || s != expected) {
        std::cerr << "before error " << result.before.error << " != " << before.error << "; aspect "
                  << result.before.aspect << " != " << before.aspect << "; range " << result.before.range
                  << " != " << before.range << "; approach " << result.before.approach
                  << " != " << before.approach << "; command " << result.movement.turn << ","
                  << result.movement.speed << " != " << command.turn << "," << command.speed << "; done "
                  << completed << " != " << done << "; standing " << a.standing << " != " << standing
                  << '\n';
        f.fail("case " + std::to_string(i) + " tactic " + std::to_string(int(kind)));
      }
      auto aims = f.integer<uint8_t>();
      if(aims != 1) {
        f.fail("aim count");
      }
      auto aspect = f.integer<int16_t>();
      auto target = f.integer<int16_t>();
      if(result.aim_aspect != aspect || target != -1) {
        f.fail("aim command");
      }
    }
    f.require_end();
    std::cout << count << " original combat-state decisions, timers and aim commands match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

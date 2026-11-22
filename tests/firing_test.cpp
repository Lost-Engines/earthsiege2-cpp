#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/firing.h"
#include "simulation/systems.h"
using earthsiege2::arbitrate_power;
using earthsiege2::begin_firing_tick;
using earthsiege2::binary_reader;
using earthsiege2::end_firing_tick;
using earthsiege2::fire_weapon;
using earthsiege2::firing_context;
using earthsiege2::firing_state;
using earthsiege2::make_weapon;
using earthsiege2::model_transform;
using earthsiege2::projectile_type;
using earthsiege2::read_file;
using earthsiege2::read_projectile_types;
using earthsiege2::read_weapon_templates;
using earthsiege2::resource_store;
using earthsiege2::rotation_transform;
using earthsiege2::shot_kind;
using earthsiege2::shot_request;
using earthsiege2::trigger_result;
using earthsiege2::trigger_state;
using earthsiege2::trigger_weapon;
using earthsiege2::vec3;
using earthsiege2::weapon_state;
using earthsiege2::weapon_template;
using earthsiege2::weapon_tick_hooks;
using earthsiege2::world_travel_speed;
namespace {
struct capture {
  binary_reader &f;
  std::string where;
  size_t shot_count{0};
  void check(int64_t actual, int64_t expected, std::string const &name) {
    if(actual != expected) {
      f.fail(where + " " + name + ": got " + std::to_string(actual) + " expected " +
             std::to_string(expected));
    }
  }
  void mount(weapon_state &w, firing_state &s, std::span<weapon_template const> types,
             std::span<projectile_type const> projectiles) {
    auto id = f.integer<int16_t>();
    auto sub = f.integer<int16_t>();
    w = make_weapon(id, sub, types, projectiles);
    for(auto *p : {&w.destroyed, &w.recent, &w.next_recent, &w.charging}) {
      *p = f.integer<uint8_t>();
    }
    for(auto *p : {&w.refire, &w.rounds, &w.target, &w.charge}) {
      *p = f.integer<int16_t>();
    }
    w.rate = f.integer<int32_t>();
    w.refire_scale = f.integer<int16_t>();
    s.mounting = f.integer<uint8_t>();
    for(auto &v : s.offset) {
      v = f.integer<int16_t>();
    }
    for(auto &v : s.aim) {
      v = f.integer<int16_t>();
    }
    for(auto *p : {&s.selectable, &s.flash, &s.deferred, &s.spinning, &s.latched}) {
      *p = f.integer<uint8_t>();
    }
    s.cell = f.integer<uint16_t>();
    s.cells = f.integer<uint16_t>();
    s.spin_timer = f.integer<int16_t>();
  }
  auto frame_input()->model_transform {
    vec3<int16_t> angles;
    for(auto &v : angles) {
      v = f.integer<int16_t>();
    }
    auto frame = rotation_transform(angles);
    for(auto &v : frame.translation) {
      v = f.integer<int32_t>();
    }
    return frame;
  }
  void snapshot(weapon_state const &w, firing_state const &s) {
    auto rounds = f.integer<int16_t>();
    auto charge = f.integer<int16_t>();
    if(rounds != -32768) {
      check(w.rounds, rounds, "rounds");
    }
    if(charge != -32768) {
      check(w.charge, charge, "charge");
    }
    check(w.refire, f.integer<int16_t>(), "refire");
    for(auto v : {w.recent, w.next_recent, s.selectable, s.flash, s.deferred, s.spinning, s.latched}) {
      check(v, f.integer<uint8_t>(), "mount flag");
    }
    check(s.cell, f.integer<uint16_t>(), "cell");
  }
  void shots(std::span<shot_request const> events) {
    auto n = f.integer<uint8_t>();
    check(events.size(), n, "shot count");
    shot_count += n;
    for(auto const &r : events) {
      check(int(r.kind), f.integer<uint8_t>(), "shot kind");
      check(r.subtype, f.integer<int16_t>(), "subtype");
      check(r.owner, f.integer<int16_t>(), "owner");
      if(r.kind == shot_kind::beam) {
        for(auto v : r.frame.basis) {
          check(v, f.integer<int16_t>(), "beam basis");
        }
        check(r.frame.type, f.integer<uint8_t>(), "frame type");
        check(r.frame.flags, f.integer<uint8_t>(), "frame flags");
        for(auto v : r.frame.translation) {
          check(v, f.integer<int32_t>(), "beam origin");
        }
        check(r.range, f.integer<int32_t>(), "range");
        check(r.power, f.integer<int16_t>(), "beam power");
      } else {
        for(auto v : r.frame.translation) {
          check(v, f.integer<int32_t>(), "shot origin");
        }
        for(auto v : r.angles) {
          check(v, f.integer<int16_t>(), "shot angle");
        }
        if(r.kind == shot_kind::powered) {
          check(r.power, f.integer<int16_t>(), "power");
        }
        if(r.kind == shot_kind::rocket) {
          check(r.speed, f.integer<int16_t>(), "speed");
        }
      }
    }
  }
  void triggered(trigger_result const &r, trigger_state const &t, std::span<weapon_state const> weapons,
                 std::span<firing_state const> states) {
    check(r.fired, f.integer<uint8_t>(), "fired");
    check(t.single, f.integer<uint8_t>(), "single");
    for(auto v : t.eo) {
      check(v, f.integer<int16_t>(), "EO");
    }
    shots(r.shots);
    for(size_t i{0}; i < weapons.size(); ++i) {
      snapshot(weapons[i], states[i]);
    }
  }
};
struct updates final : weapon_tick_hooks {
  std::span<firing_state> states;
  std::span<weapon_template const> types;
  std::span<projectile_type const> projectiles;
  firing_context context;
  std::vector<shot_request> shots;
  void begin(size_t i, weapon_state &w, int16_t delta) override {
    begin_firing_tick(w, states[i], delta);
  }
  void end(size_t i, weapon_state &w) override {
    auto events = end_firing_tick(w, states[i], types[w.id], projectiles, context);
    shots.insert(shots.end(), events.begin(), events.end());
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 4) {
      throw std::runtime_error{"expected resources, original firing and speed fixtures"};
    }
    resource_store resources{argv[1]};
    auto types = read_weapon_templates(resources.read("dat/weapons.dat"));
    auto projectiles = read_projectile_types(resources.read("dat/proj.dat"));
    auto raw = read_file(argv[2]);
    binary_reader f{raw, "firing"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2FIR01") {
      f.fail("magic");
    }
    capture test{f, {}, 0};
    auto speed_bytes = read_file(argv[3]);
    binary_reader speeds{speed_bytes, "firing speeds"};
    speeds.take(8);
    auto speed_cases = speeds.integer<uint16_t>();
    for(size_t i{0}; i < speed_cases; ++i) {
      bool flyer = speeds.integer<uint8_t>();
      auto speed = speeds.integer<int16_t>();
      auto expected = speeds.integer<int16_t>();
      auto w = make_weapon(13, 0, types, projectiles);
      firing_state s;
      s.mounting = 4;
      firing_context c;
      c.travel_speed = world_travel_speed(speed, flyer);
      auto shots = fire_weapon(w, s, types.at(13), projectiles, c);
      if(shots.size() != 1 || shots[0].speed != expected) {
        speeds.fail("missile travel speed");
      }
    }
    speeds.require_end();
    auto direct = f.integer<uint16_t>();
    for(size_t i{0}; i < direct; ++i) {
      test.where = "dispatch " + std::to_string(i);
      weapon_state w;
      firing_state s;
      test.mount(w, s, types, projectiles);
      firing_context c;
      c.travel_speed = 240;                                                    // Native fixture owner speed scalar is 123.
      c.world = test.frame_input();
      c.bone = test.frame_input();
      c.unlimited = f.integer<uint8_t>();
      auto shots = fire_weapon(w, s, types[w.id], projectiles, c);
      test.shots(shots);
      test.snapshot(w, s);
    }
    auto world = rotation_transform({0, 0, 0});
    world.translation = {1000, 2000, 3000};
    std::array bones{rotation_transform({0, 0, 0}), rotation_transform({0, 0, 0})};
    auto triggers = f.integer<uint16_t>();
    for(size_t i{0}; i < triggers; ++i) {
      test.where = "trigger " + std::to_string(i);
      std::array<weapon_state, 2> weapons;
      std::array<firing_state, 2> states;
      for(size_t j{0}; j < 2; ++j) {
        test.mount(weapons[j], states[j], types, projectiles);
      }
      bool linked = f.integer<uint8_t>();
      bool pressed = f.integer<uint8_t>();
      bool free = f.integer<uint8_t>();
      trigger_state t;
      auto r = trigger_weapon(weapons, states, types, projectiles, bones, world, 0,
                              linked ? std::optional<size_t>{1} : std::nullopt, t, pressed, free, 0, 240);
      test.triggered(r, t, weapons, states);
    }
    auto histories = f.integer<uint16_t>();
    size_t ticks{0};
    for(size_t i{0}; i < histories; ++i) {
      std::array<weapon_state, 1> weapons;
      std::array<firing_state, 1> states;
      test.mount(weapons[0], states[0], types, projectiles);
      auto delta = f.integer<int16_t>();
      bool free = f.integer<uint8_t>();
      auto frames = f.integer<uint16_t>();
      trigger_state t;
      updates hooks;
      hooks.states = states;
      hooks.types = types;
      hooks.projectiles = projectiles;
      hooks.context = {world, bones[0], 0, free, 240};
      for(size_t frame{0}; frame < frames; ++frame) {
        test.where = "history " + std::to_string(i) + " frame " + std::to_string(frame);
        bool pressed = f.integer<uint8_t>();
        auto r = trigger_weapon(weapons, states, types, projectiles, bones, world, 0, std::nullopt, t,
                                pressed, free, 0, 240);
        test.triggered(r, t, weapons, states);
        hooks.shots.clear();
        auto budget = arbitrate_power(weapons, 100, 0, true, free, delta, &hooks);
        test.check(budget, f.integer<int16_t>(), "power left");
        test.snapshot(weapons[0], states[0]);
        test.shots(hooks.shots);
        ++ticks;
      }
    }
    f.require_end();
    std::cout << direct << " original dispatches, " << triggers << " triggers and " << ticks
              << " fire/charge ticks match (" << test.shot_count << " shots)\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

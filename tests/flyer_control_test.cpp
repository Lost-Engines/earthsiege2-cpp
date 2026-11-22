#include <cstdlib>
#include <iostream>
#include "simulation/flyer_control.h"
#include "support/native_fixture.h"
using earthsiege2::binary_reader;
using earthsiege2::flyer_altitude;
using earthsiege2::flyer_attack;
using earthsiege2::flyer_controls;
using earthsiege2::flyer_formation_throttle;
using earthsiege2::flyer_pitch;
using earthsiege2::flyer_steer;
using earthsiege2::flyer_target;
using earthsiege2::read_file;
using earthsiege2::shot_kind;
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original flyer-control fixture"};
    }
    auto raw = read_file(argv[1]);
    binary_reader f{raw};
    f.take(8);
    auto count = f.integer<uint32_t>();
    size_t shots{0};
    for(unsigned i{0}; i < count; ++i) {
      earthsiege2::fixture::native_capture check{f, std::to_string(i)};
      auto op = f.integer<uint8_t>();
      flyer_controls s;
      s.angles = check.vector<int16_t>();
      s.position = check.vector<int32_t>();
      s.rates = check.vector<int16_t>();
      s.bank_rate = f.integer<int32_t>();
      s.ground = f.integer<int32_t>();
      s.bank_limit = f.integer<int32_t>();
      s.backing_pitch = f.integer<int32_t>();
      s.nominal = f.integer<int32_t>();
      s.speed = f.integer<int32_t>();
      s.formation_throttle = f.integer<int32_t>();
      s.phase = f.integer<int32_t>();
      s.missile = f.integer<int32_t>();
      s.refire = f.integer<int32_t>();
      s.aim_gate = f.integer<int32_t>();
      s.delta = f.integer<int32_t>();
      s.backing = f.integer<int32_t>();
      flyer_target t;
      t.position = check.vector<int32_t>();
      t.heading = f.integer<int16_t>();
      t.speed = f.integer<int16_t>();
      t.feedforward = f.integer<int16_t>();
      f.integer<uint8_t>();
      std::vector<int> args(f.integer<uint8_t>());
      for(auto &v : args) {
        v = f.integer<int32_t>();
      }
      auto axes{[&](auto const &a){
        for(auto v : a) {
          check.check(v, f.integer<int32_t>(), "axis");
        }
        check.check(s.ground, f.integer<int32_t>(), "ground");
      }};
      switch(op) {
      case 0:
        check.check(flyer_pitch(s, args[0]), f.integer<int32_t>(), "pitch");
        break;
      case 1:
        check.check(flyer_altitude(s, args[0]), f.integer<int32_t>(), "altitude");
        break;
      case 2:
        axes(flyer_steer(s, args[0], args[1], args[2] ? &t : nullptr));
        break;
      case 3:
        check.check(flyer_formation_throttle(s, t, args[0], args[1], args[2]), f.integer<int16_t>(),
                    "formation");
        break;
      case 4:
        {
        auto result = flyer_attack(s, t, 4500);
        for(auto v : {s.phase, s.missile, s.refire, s.formation_throttle}) {
          check.check(v, f.integer<int16_t>(), "state");
        }
        axes(result.axes);
        check.check(result.shots.size(), f.integer<uint8_t>(), "shots");
        for(auto const &r : result.shots) {
          check.check(r.kind == shot_kind::rocket, f.integer<uint8_t>(), "shot kind");
          check.check(r.subtype, f.integer<int16_t>(), "shot type");
          for(auto v : r.frame.translation) {
            check.check(v, f.integer<int32_t>(), "muzzle");
          }
          for(auto v : r.angles) {
            check.check(v, f.integer<int16_t>(), "shot angles");
          }
          check.check(r.speed, f.integer<int16_t>(), "speed");
          ++shots;
        }
        break;
      }
      default:
        f.fail("op");
      }
    }
    f.require_end();
    std::cout << count << " original aircraft decisions and " << shots << " shots match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

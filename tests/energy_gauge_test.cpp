#include "resources/resource_store.h"
#include "simulation/systems.h"
#include <iostream>
using namespace earthsiege2;
int main(int argc, char **argv) try {
  if(argc != 3)
    throw std::runtime_error{"expected resources and native gauge fixture"};
  resource_store resources{argv[1]};
  auto types = read_weapon_templates(resources.read("dat/weapons.dat"));
  auto projectiles = read_projectile_types(resources.read("dat/proj.dat"));
  auto raw = read_file(argv[2]);
  binary_reader f{raw, "energy gauge"};
  auto magic = f.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2GAU01")
    f.fail("magic");
  auto histories = f.integer<uint16_t>(), steps = f.integer<uint16_t>();
  for(int history = 0; history < histories; ++history) {
    auto id = f.integer<int16_t>(), target = f.integer<int16_t>();
    auto w = make_weapon(id, 0, types, projectiles);
    w.target = w.charge = target;
    w.gauge_position = target;
    push_energy_gauge(w);
    auto check = [&](int step) {
      auto want_target = f.integer<int16_t>(), charge = f.integer<int16_t>();
      auto gauge = f.integer<int32_t>();
      bool changed = f.integer<uint8_t>(), next = f.integer<uint8_t>();
      if(w.target != want_target || w.charge != charge || w.gauge_position != gauge ||
         w.power_changed != changed || w.next_power_changed != next)
        f.fail("history " + std::to_string(history) + " step " + std::to_string(step));
    };
    check(-1);
    for(int step = 0; step < steps; ++step) {
      auto action = f.integer<uint8_t>();
      auto change = f.integer<int16_t>(), delta = f.integer<int16_t>();
      if(action == 1)
        adjust_weapon_power(w, change);
      if(action == 2)
        w.target = 820;
      if(action != 3)
        arbitrate_power({&w, 1}, 1000, 0, true, false, delta);
      push_energy_gauge(w);
      if(action == 4)
        push_energy_gauge(w);
      check(step);
    }
  }
  if(f.remaining())
    f.fail("trailing bytes");
  std::cout << histories * steps << " native energy gauge updates\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return 1;
}

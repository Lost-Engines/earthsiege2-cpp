#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/herc_impact.h"
using earthsiege2::binary_reader;
using earthsiege2::component_hit;
using earthsiege2::damage_effects;
using earthsiege2::damage_table;
using earthsiege2::direct_herc_damage;
using earthsiege2::fit_weapon_damage;
using earthsiege2::herc_health_state;
using earthsiege2::herc_impact_context;
using earthsiege2::herc_impact_world;
using earthsiege2::projectile_ray;
using earthsiege2::random_state;
using earthsiege2::read_damage_table;
using earthsiege2::read_file;
using earthsiege2::read_weapon_templates;
using earthsiege2::resource_store;
using earthsiege2::vec3;
struct test_world : herc_impact_world, damage_effects {
  herc_health_state &h;
  damage_table const &table;
  random_state &random;
  bool available{false};
  bool dead{false};
  bool model{true};
  int16_t recovered{-1};
  test_world(herc_health_state &h, damage_table const &t, random_state &r)
    : h{h},
      table{t},
      random{r} {}
  auto component_position(size_t)->vec3<int32_t> override {
    return {};
  }
  void damage(size_t i, int16_t amount, int) override {
    h.components.apply(table, i, amount, random, *this);
  }
  auto collision(projectile_ray const &)->std::optional<component_hit> override {
    return {};
  }
  auto effect_available()->bool override {
    return available;
  }
  void effect(int16_t, vec3<int32_t> const &) override {}
  void message(int) override {}
  void shake() override {}
  void debris(int, vec3<int32_t> const &) override {}
  void destroyed(size_t, bool &) override {}
  void destroy_mount(size_t) override {
    dead = true;
    model = false;
  }
  void recover_mount(size_t, int16_t condition) override {
    recovered = condition;
  }
};
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and original mount-loss fixture"};
    }
    resource_store resources{argv[1]};
    auto base = read_damage_table(resources.read("dmg/outlaw.dmg"));
    auto weapons = read_weapon_templates(resources.read("dat/weapons.dat"));
    auto data = read_file(argv[2]);
    binary_reader f{data};
    auto magic = f.take(8);
    if(std::string(magic.begin(), magic.end()) != "ES2MTL01") {
      throw std::runtime_error{"bad fixture"};
    }
    auto count = f.integer<uint32_t>();
    for(unsigned i{0}; i < count; ++i) {
      int id = f.integer<int16_t>();
      int slot = f.integer<uint8_t>();
      herc_impact_context c;
      c.destructible_mounts = f.integer<uint8_t>();
      c.side = f.integer<uint8_t>();
      auto degree = f.integer<int16_t>();
      auto seed = f.integer<uint16_t>();
      bool dead = f.integer<uint8_t>();
      bool effects = f.integer<uint8_t>();
      auto amount = f.integer<int16_t>();
      auto table = base;
      fit_weapon_damage(table, slot, weapons.at(id));
      herc_health_state h{table};
      h.components.main[19 + slot] = table.pieces[19 + slot].armour * degree / 256;
      h.components.internals[12 + slot] = table.internals[12 + slot] * degree / 256;
      random_state random{int16_t(seed)};
      test_world w{h, table, random};
      w.dead = dead;
      w.model = !dead;
      w.available = effects;
      projectile_ray shot;
      shot.armour = amount;
      direct_herc_damage(h, table, c, 19 + slot, {}, shot, random, w);
      auto require{[&](bool v, std::string const &what){
        if(!v) {
          throw std::runtime_error{"mount case " + std::to_string(i) + " " + what};
        }
      }};
      for(auto const *values : {&h.components.main, &h.components.internals, &h.components.active}) {
        for(auto v : *values) {
          require(v == f.integer<int16_t>(), "health");
        }
      }
      require(w.dead == bool(f.integer<uint8_t>()), "disabled");
      require(w.model == bool(f.integer<uint8_t>()), "model");
      require(w.recovered == f.integer<int16_t>(), "salvage");
      auto const &state{random.snapshot()};
      for(auto v : state.words) {
        require(v == f.integer<uint16_t>(), "random word");
      }
      require(state.first == f.integer<uint8_t>(), "random first");
      require(state.second == f.integer<uint8_t>(), "random second");
    }
    f.require_end();
    std::cout << count << " original mount-loss paths match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

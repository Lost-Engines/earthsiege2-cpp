#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/scene_renderer.h"
#include "simulation/mission_runtime.h"
using earthsiege2::ammunition_weapon;
using earthsiege2::binary_reader;
using earthsiege2::equipment_pod;
using earthsiege2::mission_block;
using earthsiege2::mission_runtime;
using earthsiege2::pilot_controls;
using earthsiege2::read_file;
using earthsiege2::read_mission_script;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::weapon_state;
namespace {
void require(bool ok, std::string const &why) {
  if(!ok) {
    throw std::runtime_error{why};
  }
}
} // anonymous namespace
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"expected resources and mission fixture"};
  }
  resource_store resources{argv[1]};
  auto bytes = read_file(argv[2]);
  binary_reader f{bytes};
  f.take(8);
  auto blob = [&]{ return f.take(f.integer<uint32_t>()); };
  auto script = read_mission_script(blob());
  auto squad = read_squad(blob());
  auto &member = squad.members.front();
  size_t equipped{};
  for(size_t i = 0; i < member.weapons.size(); ++i) {
    if(member.weapons[i] && member.weapons[i] != 27) {
      member.weapons[i] = equipped++ ? 7 : 13;
      member.ammunition[i] = 0;
    }
  }
  require(equipped >= 2, "fixture needs both missile and laser mounts");
  // Give the opposing HERCs energy weapons so the player-only refund is observable.
  for(auto &row : script.tables[size_t(mission_block::hercs)]) {
    for(size_t slot = 21; slot < 31; ++slot) {
      if(row.at(slot) > 0 && row[slot] != 27) {
        row[slot] = 7;
  }
    }
      }

  for(int ammunition : {-1, 0, 1, 2}) {
    for(int protection : {-1, 0, 1, 2}) {
      script.header[5] = ammunition;
      script.header[6] = protection;
      script.header[7] = (ammunition + protection + 2) % 4;
      std::array<int16_t, 1000> flags{};
      scene_loader loader{resources};
      auto scene = loader.load(script, squad.members);
      scene_renderer renderer{resources, scene};
      auto rigs = renderer.rigs(scene);
      mission_runtime world{resources, script, scene, rigs, squad.members, flags, [&](size_t id){
                              return renderer.replace_model(scene, id);
                            }};
      auto &combat = world.combat();
      auto player = world.player();
      auto &h = *combat.herc(player);
      auto before = h.health.components.main;
      combat.damage(player, 0, 50);
      require((h.health.components.main == before) == (protection == 1), "player protection header was lost");
      require(!combat.unit(player).invulnerable,
              "protection must not exclude the player from enemy targeting");
      auto enemy = std::ranges::find_if(combat.ordered_units(),
                                        [&](auto const &u){ return u.side != 0 && combat.herc(u.id); });
      require(enemy != combat.ordered_units().end(), "fixture needs an enemy HERC");
      auto &other = *combat.herc(enemy->id);
      before = other.health.components.main;
      combat.damage(enemy->id, 0, 50);
      require(other.health.components.main != before, "training protection leaked to an enemy");
      h.health.shields.front = h.health.shields.rear = 500;
      combat.blast(player, 30, scene.actors[player].position, 1000, -1);
      require(h.health.shields.front + h.health.shields.rear == 971,
              "protection wrongly blocked shield damage");
      for(auto &a : scene.actors) {
        a.waiting = false;
      }
      auto charge = [&](size_t id){
        auto &unit = *combat.herc(id);
        unit.power.pool = 5000;
        unit.power.reactor = 0;
        unit.health.shields = {};
        bool energy{};
        for(auto &w : unit.weapons) {
          if(w.id && w.id != 27 && !equipment_pod(w.id) && !ammunition_weapon(w.id)) {
            w.charge = 0;
            w.target = 960;
            energy = true;
          }
        }
        require(energy, "fixture needs a charging energy weapon");
        combat.tick_systems(id, 81, 0);
        return unit.power.pool;
      };
      auto player_pool = charge(player);
      require((player_pool == 5000) == (ammunition == 1), "player energy refund header was lost");
      require(charge(enemy->id) < 5000, "free energy leaked to an enemy");
      for(auto &a : scene.actors) {
        a.waiting = a.group != 0;
      }
      auto launcher = std::ranges::find(h.weapons, int16_t(13), &weapon_state::id);
      require(launcher != h.weapons.end(), "missing launcher");
      h.power.selected = launcher - h.weapons.begin();
      auto rounds = launcher->rounds;
      pilot_controls controls;
      controls.fire = true;
      world.step(controls);
      require(world.ordnance().active_count() > 0, "player trigger did not fire");
      require(launcher->rounds == rounds - (ammunition == 1 ? 0 : 1), "player ammunition header was lost");
    }
  }
  std::cout
      << "16 mission header combinations preserve player damage, shields, ammunition and energy rules\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

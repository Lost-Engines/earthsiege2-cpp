#include <cstdlib>
#include <iostream>
#include "render/scene_renderer.h"
#include "simulation/mission_drop_pods.h"
#include "simulation/mission_herc_ai.h"
using earthsiege2::binary_reader;
using earthsiege2::combat_event;
using earthsiege2::combat_events;
using earthsiege2::compile_mission;
using earthsiege2::herc_state;
using earthsiege2::mission_combat;
using earthsiege2::mission_compile_state;
using earthsiege2::mission_drop_pods;
using earthsiege2::mission_herc_ai;
using earthsiege2::mission_motion;
using earthsiege2::mission_ordnance;
using earthsiege2::mission_rule_events;
using earthsiege2::mission_rules;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_mission_source;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::rocket_input;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::vec3;
namespace {
void require(bool b, std::string const &label) {
  if(!b) {
    throw std::runtime_error{label};
  }
}
struct output : combat_events, mission_rule_events {
  mission_rules *rules{};
  mission_herc_ai *ai{};
  mission_drop_pods *pods{};
  std::vector<combat_event> events;
  void emit(combat_event const &e) override {
    events.push_back(e);
    if(rules) {
      rules->handle(e);
    }
    if(ai) {
      ai->handle(e);
    }
  }
  void mission_message(int, bool) override {}
  void order_changed(size_t g) override {
    if(ai) {
      ai->orders_changed(g);
    }
  }
  void launch_drop_pod(size_t g, vec3<int32_t> const &p) override {
    if(pods) {
      pods->launch(g, p);
    }
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and captured squad"};
    }
    resource_store resources{argv[1]};
    auto bytes = read_file(argv[2]);
    binary_reader f{bytes};
    f.take(8);
    auto blob = [&]{ return f.take(f.integer<uint32_t>()); };
    blob();
    auto squad = read_squad(blob());
    mission_compile_state compilation;
    auto compiled = compile_mission(read_mission_source(resources.read("msn/train8.msn", program::shell)),
                                    resources.read("msn/train8.eng", program::shell), compilation);
    auto &script = compiled.script;
    scene_loader loader{resources};
    auto scene = loader.load(script, squad.members);
    scene_renderer renderer{resources, scene};
    auto rigs = renderer.rigs(scene);
    output out;
    mission_motion *moving{};
    mission_combat combat{resources, scene, rigs, squad.members, out, [&](size_t id){
                            auto rig = renderer.replace_model(scene, id);
                            if(moving) {
                              moving->replace_rig(id, rig);
                            }
                            return rig;
                          }};
    mission_motion motion{resources, scene, rigs, combat};
    moving = &motion;
    mission_rules rules{resources, script, scene, combat, motion, compilation.flags, out};
    out.rules = &rules;
    mission_ordnance ordnance{resources, scene, combat, out};
    mission_drop_pods pods{resources, scene, combat, rules, out};
    out.pods = &pods;
    mission_herc_ai ai{resources, script, scene, combat, motion, rules, ordnance, out};
    out.ai = &ai;
    auto player = *combat.player(), enemy = scene.groups.at(2).actors.front();
    auto start = scene.actors[enemy].position;
    rocket_input controls;
    size_t decisions{}, max_rounds{};
    auto projectile_step = [&](int tick){
      for(auto id = ordnance.oldest(); id; id = ordnance.newer(*id)) {
        if(ordnance.tick(*id, 81, 1, controls, scene.actors[player].position)) {
          ordnance.defer_remove(*id);
      }
        }
      ordnance.flush();
      for(auto const &u : combat.ordered_units()) {
        if(combat.herc(u.id) && !u.waiting && !u.destroyed) {
          combat.tick_systems(u.id, 81, tick * 81, [&](auto shots){ ordnance.fire(shots); });
          ai.systems(u.id, 81);
        }
      }
    };
    // First follow the authored opening, without supplying targets to the AI.
    for(int tick = 0; tick < 220; ++tick) {
      for(size_t g = 0; g < scene.groups.size(); ++g) {
        if(scene.groups[g].deployment >= 0) {
          rules.tick_deployment(g);
        } else {
          rules.tick_orders(g);
          for(auto id : scene.groups[g].actors) {
            if(combat.herc(id)) {
              ai.tick(id, 81);
              ++decisions;
            }
          }
        }
      }
      rules.tick_timers(81);
      rules.tick_actions();
      combat.tick_detection(81);
      projectile_step(tick);
    }
    require(scene.actors[enemy].position != start, "authored enemy route did not move");
    require(ai.state(enemy).policy.brain.index != int16_t(herc_state::deciding),
            "AI never selected its mission order");
    // Isolate two real loaded HERCs on the mission terrain to exercise the complete
    // acquisition -> torso -> muzzle -> projectile -> shield/damage connection.

    for(auto &a : scene.actors) {
      a.waiting = true;
    }
    scene.actors[player].waiting = scene.actors[enemy].waiting = false;
    motion.place(
        enemy,
        {150000, 150000, scene.ground.height_at(150000, 150000) + combat.herc(enemy)->profile().field(20)},
        0);
    motion.place(
        player,
        {150000, 174000, scene.ground.height_at(150000, 174000) + combat.herc(player)->profile().field(20)},
        -32768);
    combat.refresh();
    combat.share(enemy, player);
    ai.install(enemy, herc_state::facing_off);
    combat.select_target(enemy, int(player));
    ai.state(enemy).policy.keep_target = true;
    ai.reassess(enemy);
    auto &p = *combat.herc(player);
    p.health.shields.front = p.health.shields.rear = 0;
    auto damage = p.health.components.main;
    for(int tick = 0; tick < 600 && !combat.unit(player).destroyed; ++tick) {
      ai.tick(enemy, 81);
      max_rounds = std::max(max_rounds, ordnance.active_count());
      projectile_step(220 + tick);
    }
    require(max_rounds > 0, "AI did not launch a projectile");
    if(p.health.components.main == damage) {
      auto &v = ai.state(enemy);
      auto &u = combat.unit(enemy);
      std::cerr << "AI probe model=" << scene.actors[enemy].model << " state=" << v.policy.brain.index
                << " target=" << u.target << " aim=" << v.policy.aim_component << " radar=" << u.active
                << " shooter=" << u.position[0] << ',' << u.position[1] << ',' << u.position[2]
                << " heading=" << u.heading << " twist=" << v.torso->state.twist
                << " pitch=" << v.torso->state.pitch << " target at=" << scene.actors[player].position[0]
                << ',' << scene.actors[player].position[1] << ',' << scene.actors[player].position[2]
                << " max rounds=" << max_rounds << " shields=" << p.health.shields.front << ','
                << p.health.shields.rear << '\n';
      for(auto const &w : combat.herc(enemy)->weapons) {
        std::cerr << "weapon " << w.id << " rounds=" << w.rounds << " charge=" << w.charge
                  << " refire=" << w.refire << '\n';
      }
    }
    require(p.health.components.main != damage, "AI projectiles never reached posed target health");
    require(combat.unit(enemy).engaged, "firing did not mark shooter engaged");
    // A delayed mission action remains distinct from descriptor commitment.
    combat.unit(enemy).engaged = false;
    ai.install(enemy, herc_state::attacking);
    require(combat.unit(enemy).committed && !combat.unit(enemy).engaged,
            "AI commitment changed mission engagement");
    ai.install(enemy, herc_state::sleeping);
    combat.unit(enemy).engaged = true;
    require(!combat.unit(enemy).committed && combat.unit(enemy).engaged,
            "state exit erased mission engagement");
    // Selecting a target dirties the lock system exactly once, separate from radar visibility.
    p.power.changed = false;
    combat.select_target(player, int(enemy));
    require(p.power.changed, "target selection did not reset locks");
    bool visible = combat.unit(enemy).radar;
    ai.state(enemy).policy.keep_target = true;
    combat.herc(enemy)->health.radar = false;
    ai.reassess(enemy);
    require(combat.herc(enemy)->health.radar && combat.unit(enemy).radar == visible,
            "scanner switch changed visibility flag");
    std::cout << decisions
              << " authored HERC updates; joined AI aiming and projectiles damage the live target\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

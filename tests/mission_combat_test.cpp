#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/scene_renderer.h"
#include "simulation/mission_combat.h"
#include "simulation/mission_ordnance.h"
#include "simulation/mission_pilot.h"
#include "simulation/model_math.h"
using earthsiege2::actor_kind;
using earthsiege2::binary_reader;
using earthsiege2::bullet_state;
using earthsiege2::combat_event;
using earthsiege2::combat_event_kind;
using earthsiege2::combat_events;
using earthsiege2::find_projectile;
using earthsiege2::framebuffer;
using earthsiege2::mission_combat;
using earthsiege2::mission_motion;
using earthsiege2::mission_ordnance;
using earthsiege2::mission_pilot;
using earthsiege2::projectile_ray;
using earthsiege2::read_file;
using earthsiege2::read_mission_script;
using earthsiege2::read_squad;
using earthsiege2::read_structure_types;
using earthsiege2::resource_store;
using earthsiege2::rocket_input;
using earthsiege2::rotation_transform;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::scene_view;
using earthsiege2::shot_kind;
using earthsiege2::shot_request;
namespace {
struct events : combat_events {
  std::vector<combat_event> log;
  void emit(combat_event const &e) override {
    log.push_back(e);
  }
};
void require(bool b, std::string const &what) {
  if(!b) {
    throw std::runtime_error{what};
  }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and captured mission"};
    }
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader file{raw};
    file.take(8);
    auto blob = [&]{ return file.take(file.integer<uint32_t>()); };
    auto script = read_mission_script(blob());
    auto squad = read_squad(blob());
    scene_loader loader{resources};
    auto scene = loader.load(script, squad.members);
    scene_renderer renderer{resources, scene};
    auto rigs = renderer.rigs(scene);
    events out;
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
    require(combat.player() == motion.player(), "player mapping differs");
    auto player = combat.player().value();
    mission_pilot pilot{scene, motion, player, rigs[player], *combat.herc(player)};
    auto initial = scene.actors[player].position;
    for(int tick = 0; tick < 120; ++tick) {
      motion.move(player, 81);
      pilot.input({0, 256}, 81);
      combat.tick_detection(81);
      for(auto const &b : combat.snapshot()) {
        combat.tick_systems(b.id, 81, tick * 81);
      }
    }
    require(scene.actors[player].position != initial, "pilot did not move");
    require(combat.herc(player)->health.position == scene.actors[player].position,
            "health location is stale");
    auto target = std::ranges::find_if(scene.actors, [&](auto const &a){
      return a.kind == actor_kind::herc && a.group != 0 && a.side != 0;
    });
    require(target != scene.actors.end(), "fixture needs an enemy HERC");
    auto target_id = size_t(target - scene.actors.begin());
    for(auto &a : scene.actors) {
      a.waiting = true;
    }
    target->waiting = false;
    auto &h = *combat.herc(target_id);
    // Place the probe over clear ground. The collision target is obtained from
    // the animated component, rather than a hard-coded guessed torso height.
    target->position = {150000, 150000, scene.ground.highest_height() + 15000};
    target->pitch = target->roll = target->heading = 0;
    h.health.shields.front = h.health.shields.rear = 0;
    combat.refresh();
    auto centre = h.component_position(0, combat.world(target_id));
    projectile_ray shot;
    shot.owner = -1;
    shot.length = 30000;
    shot.slack = 10;
    shot.armour = 50;
    shot.shield = 50;
    shot.frame = rotation_transform({0, 0, 0});
    shot.frame.translation = centre;
    shot.frame.translation[1] -= 15000;
    auto before = h.health.components.main;
    auto distance = combat.ray(shot);
    require(distance > 0, "shot missed assembled HERC geometry");
    require(before != h.health.components.main, "unshielded hit did not reach component health");
    auto after = h.health.components.main;
    target->waiting = true;
    require(combat.ray(shot) == 0, "undeployed HERC blocked the shot");
    require(after == h.health.components.main, "undeployed HERC took damage");
    target->waiting = false;
    h.health.shields.front = h.health.shields.rear = 5000;
    auto shield = h.health.shields.front + h.health.shields.rear;
    require(combat.ray(shot) > 0, "shielded target missed");
    require(h.health.shields.front + h.health.shields.rear < shield, "shield did not absorb shot");
    require(after == h.health.components.main, "shielded shot reached armour");
    // A hit marks the shooter engaged, while activating the target's action.
    // Its action hold survives refresh and is independent of lock spoofing.
    combat.select_target(player, int(target_id));
    combat.unit(player).engaged = combat.unit(target_id).engaged = false;
    combat.unit(target_id).action = true;
    combat.unit(target_id).action_held = true;
    h.power.spoofed = false;
    auto targeted = shot;
    targeted.owner = int(player);
    targeted.armour = targeted.shield = 0;
    out.log.clear();
    require(combat.ray(targeted) > 0, "selected target missed");
    require(combat.unit(player).engaged && !combat.unit(target_id).engaged,
            "hit assigned engagement to the wrong object");
    auto actions = [&]{
      return std::ranges::count(out.log, combat_event_kind::engagement, &combat_event::kind);
    };
    require(actions() == 0, "held engagement action fired");
    combat.unit(target_id).action_held = false;
    h.power.spoofed = true;
    require(combat.ray(targeted) > 0 && actions() == 1,
            "missile spoofing incorrectly suppressed a mission action");
    // Real projectile type records travel through the same world collision path.
    mission_ordnance rounds{resources, scene, combat, out};
    h.health.shields.front = h.health.shields.rear = 0;
    auto start_damage = h.health.components.main;
    auto pi = find_projectile(combat.catalog.projectiles, 2, 0);
    shot_request bullet;
    bullet.kind = shot_kind::bullet;
    bullet.projectile = pi;
    bullet.subtype = 0;
    bullet.owner = -1;
    bullet.frame = shot.frame;
    bullet.frame.translation[1] += 8000;
    bullet.angles = {0, 0, 0};
    rounds.fire(std::span{&bullet, 1});
    require(rounds.active_count() == 1, "bullet was not allocated");
    auto bullet_id = rounds.oldest().value();
    auto launch = std::get<bullet_state>(rounds.entry(bullet_id).state).position;
    require(launch == bullet.frame.translation, "bullet moved on spawn tick");
    rocket_input rocket_control;
    for(int tick = 0; tick < 12 && rounds.active_count(); ++tick) {
      for(auto id = rounds.oldest(); id; id = rounds.newer(*id)) {
        if(rounds.tick(*id, 81, 1, rocket_control, {})) {
          rounds.defer_remove(*id);
      }
        }
      rounds.flush();
    }
    require(rounds.active_count() == 0, "bullet passed through target or failed to expire");
    require(h.health.components.main != start_damage, "travelling bullet did not damage target");
    // A missed beam still has visible segments, all retained until the frame flush.
    auto beam_index = find_projectile(combat.catalog.projectiles, 4, 0);
    shot_request beam;
    beam.kind = shot_kind::beam;
    beam.projectile = beam_index;
    beam.subtype = 0;
    beam.owner = -1;
    beam.frame = shot.frame;
    beam.frame.translation[0] += 50000;
    beam.range = 12500;
    beam.power = 1024;
    rounds.fire(std::span{&beam, 1});
    require(rounds.active_count() == 3, "beam was not segmented by original 5000-unit span");
    for(auto id = rounds.oldest(); id; id = rounds.newer(*id)) {
      require(rounds.tick(*id, 81, 1, rocket_control, {}), "beam lifetime changed");
      rounds.defer_remove(*id);
    }
    require(rounds.oldest().has_value() && !rounds.active_count(),
            "deferred removal did not retain pool slots");
    rounds.flush();
    require(!rounds.oldest(), "projectile pool did not flush");
    // Credit must travel from a real owned hit through the HERC consequence
    // callback, exactly once when a still-mobile opponent is neutralised.
    auto kills = combat.herc(player)->score.kills[0];
    shot.owner = int(player);
    shot.armour = shot.shield = 10000;
    h.health.shields.front = h.health.shields.rear = 0;
    for(int attempt = 0; attempt < 12 && !h.health.destroyed && !h.health.immobile; ++attempt) {
      combat.ray(shot);
    }
    require(h.health.destroyed || h.health.immobile, "owned shot did not neutralise opponent");
    require(combat.herc(player)->score.kills[0] == kills + 1, "neutralisation did not credit player");
    for(int attempt = 0; attempt < 3; ++attempt) {
      combat.ray(shot);
    }
    require(combat.herc(player)->score.kills[0] == kills + 1, "already disabled opponent scored twice");
    // Exercise a complete, real structure collapse and renderer/physics replacement.
    auto types = read_structure_types(resources.read("dat/bases.dat"));
    auto building = std::ranges::find_if(scene.actors, [&](auto const &a){
      return a.kind == actor_kind::structure && types.at(a.type).hulk >= 0 && !types.at(a.type).invulnerable;
    });
    require(building != scene.actors.end(), "fixture needs a wreckable structure");
    size_t bid = size_t(building - scene.actors.begin());
    building->waiting = false;
    auto const &type = types.at(building->type);
    auto old_model = combat.model(bid).root;
    for(size_t i = 0; i < type.components.size(); ++i) {
      combat.damage(bid, int16_t(i), type.components[i].maximum_damage);
    }
    for(int i = 0; i < 100; ++i) {
      combat.tick_building(bid, 81);
    }
    require(combat.structure(bid)->dead && combat.structure(bid)->hulk, "building collapse did not complete");
    require(building->model == "dgs/bhulks.dgs" && building->root == type.hulk, "wrong wreck selected");
    require(combat.model(bid).root != old_model, "wreck kept the standing geometry");
    require(std::ranges::any_of(out.log,
                                [&](auto const &e){
                                  return e.kind == combat_event_kind::model_changed && e.actor == int(bid);
                                }),
            "wreck replacement was not published");
    framebuffer frame;
    scene_view view;
    view.position = building->position;
    view.position[1] -= 8000;
    view.position[2] += 4000;
    view.angles = {-4096, 0, 0};
    view.bounds = {0, 0, 639, 479};
    view.projection = {9, 256, 256, {320, 240}};
    renderer.draw(frame, scene, view);
    // All living and initial-wreck building records must construct and survive
    // ordinary idle/collapse ticks without referring to another shape's cells.
    size_t buildings{};
    for(auto const &entry : combat.snapshot()) {
      if(combat.structure(entry.id)) {
        scene.actors[entry.id].waiting = false;
        combat.tick_building(entry.id, 81);
        ++buildings;
      }
    }
    std::cout << "Mission joins movement, posed hits, shields, undeployed actors and wreck replacement; "
              << buildings << " structures tick\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

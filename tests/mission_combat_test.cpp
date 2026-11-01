#include "render/scene_renderer.h"
#include "simulation/mission_combat.h"
#include "simulation/mission_pilot.h"
#include "simulation/model_math.h"
#include <algorithm>
#include <iostream>
using namespace earthsiege2;
namespace {
struct events : combat_events {
  std::vector<combat_event> log;
  void emit(combat_event const &e) override {
    log.push_back(e);
  }
};
void require(bool b, std::string const &what) {
  if(!b)
    throw std::runtime_error{what};
}
} // namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3)
      throw std::runtime_error{"expected resources and captured mission"};
    resource_store resources{argv[1]};
    auto raw = read_file(argv[2]);
    binary_reader file{raw};
    file.take(8);
    auto blob = [&] { return file.take(file.integer<uint32_t>()); };
    auto script = read_mission_script(blob());
    auto squad = read_squad(blob());
    scene_loader loader{resources};
    auto scene = loader.load(script, squad.members);
    scene_renderer renderer{resources, scene};
    auto rigs = renderer.rigs(scene);
    events out;
    mission_motion *moving{};
    mission_combat combat{resources, scene, rigs, squad.members, out, [&](size_t id) {
                            auto rig = renderer.replace_model(scene, id);
                            if(moving)
                              moving->replace_rig(id, rig);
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
      for(auto const &b : combat.snapshot())
        combat.tick_systems(b.id, 81, tick * 81);
    }
    require(scene.actors[player].position != initial, "pilot did not move");
    require(combat.herc(player)->health.position == scene.actors[player].position,
            "health location is stale");
    auto target = std::ranges::find_if(scene.actors, [&](auto const &a) {
      return a.kind == actor_kind::herc && a.group != 0 && a.side != 0;
    });
    require(target != scene.actors.end(), "fixture needs an enemy HERC");
    auto target_id = size_t(target - scene.actors.begin());
    for(auto &a : scene.actors)
      a.waiting = true;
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
    // Exercise a complete, real structure collapse and renderer/physics replacement.
    auto types = read_structure_types(resources.read("dat/bases.dat"));
    auto building = std::ranges::find_if(scene.actors, [&](auto const &a) {
      return a.kind == actor_kind::structure && types.at(a.type).hulk >= 0 && !types.at(a.type).invulnerable;
    });
    require(building != scene.actors.end(), "fixture needs a wreckable structure");
    size_t bid = size_t(building - scene.actors.begin());
    building->waiting = false;
    auto const &type = types.at(building->type);
    auto old_model = combat.model(bid).root;
    for(size_t i = 0; i < type.components.size(); ++i)
      combat.damage(bid, int16_t(i), type.components[i].maximum_damage);
    for(int i = 0; i < 100; ++i)
      combat.tick_building(bid, 81);
    require(combat.structure(bid)->dead && combat.structure(bid)->hulk, "building collapse did not complete");
    require(building->model == "dgs/bhulks.dgs" && building->root == type.hulk, "wrong wreck selected");
    require(combat.model(bid).root != old_model, "wreck kept the standing geometry");
    require(std::ranges::any_of(out.log,
                                [&](auto const &e) {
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
    for(auto const &entry : combat.snapshot())
      if(combat.structure(entry.id)) {
        scene.actors[entry.id].waiting = false;
        combat.tick_building(entry.id, 81);
        ++buildings;
      }
    std::cout << "Mission joins movement, posed hits, shields, undeployed actors and wreck replacement; "
              << buildings << " structures tick\n";
    return 0;
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/mission_visuals.h"
#include "simulation/fixed_math.h"
using earthsiege2::actor_kind;
using earthsiege2::aim_angles;
using earthsiege2::binary_reader;
using earthsiege2::combat_kind;
using earthsiege2::compile_mission;
using earthsiege2::fast_distance_2d;
using earthsiege2::framebuffer;
using earthsiege2::mission_compile_state;
using earthsiege2::mission_runtime;
using earthsiege2::mission_scene;
using earthsiege2::mission_visuals;
using earthsiege2::model_part_node;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_mission_source;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::rocket_input;
using earthsiege2::rotation_transform;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::scene_view;
using earthsiege2::transform_point;
using earthsiege2::vec3;
namespace {
void require(bool value, std::string const &label) {
  if(!value) {
    throw std::runtime_error{label};
  }
}
void picture(resource_store const &r, scene_renderer &renderer, mission_scene &scene, mission_runtime &world,
             size_t id, std::filesystem::path const &path) {
  scene_view view;
  view.position = scene.actors[id].position;
  view.position[0] += 6000;
  view.position[1] -= 12000;
  view.position[2] += 4500;
  auto look = scene.actors[id].position;
  look[2] += 1500;
  view.angles = aim_angles(view.position, look);
  view.projection = {9, 512, 256, {320, 240}};
  view.bounds = {0, 0, 639, 479};
  mission_visuals visuals{r};
  framebuffer image;
  visuals.draw(image, renderer, scene, world, view);
  image.save(path, renderer.colours());
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    require(argc >= 3, "expected game assets and squad fixture");
    resource_store r{argv[1]};
    auto data = read_file(argv[2]);
    binary_reader f{data};
    f.take(8);
    f.take(f.integer<uint32_t>());
    auto squad = read_squad(f.take(f.integer<uint32_t>()));
    for(int kind : {-1, 8, 11, 34, 47}) {
      std::string mission = kind == 34 ? "c1_07" : kind == 47 ? "c2_01" : "c1_06";
      mission_compile_state compilation;
      auto compiled = compile_mission(read_mission_source(r.read("msn/" + mission + ".msn", program::shell)),
                                      r.read("msn/" + mission + ".eng", program::shell), compilation);
      scene_loader loader{r};
      auto scene = loader.load(compiled.script, squad.members);
      scene_renderer renderer{r, scene};
      auto rigs = renderer.rigs(scene);
      mission_runtime world{
          r, compiled.script, scene, rigs, squad.members, compilation.flags, [&](size_t id){
            return renderer.replace_model(scene, id);
          }};
      if(kind < 0) {
        size_t convoy_count{0};
        for(size_t g{0}; g < scene.groups.size(); ++g) {
          auto const &members{scene.groups[g].actors};
          if(members.size() != 4 || scene.actors[members[0]].type != 45 ||
             scene.actors[members[0]].kind != actor_kind::structure || world.rules().route(g).size() < 2) {
            continue;
          }
          ++convoy_count;
          for(auto id : members) {
            scene.actors[id].waiting = false;
          }
          world.combat().refresh();
          auto start = scene.actors[members[0]].position;
          auto destination = world.rules().waypoint(g, 1).value();
          auto range{[&](vec3<int32_t> p){
            return fast_distance_2d(p[0] - destination[0], p[1] - destination[1]);
          }};
          for(int tick{0}; tick < 250; ++tick) {
            for(auto id : members) {
              world.buildings().tick(id, 81);
            }
          }
          std::cout << mission << " convoy " << g << " range " << range(start) << " -> "
                    << range(scene.actors[members[0]].position) << '\n';
          require(range(scene.actors[members[0]].position) < range(start) - 1000,
                  "convoy did not advance along authored route");
          require(world.buildings().vehicle(members[1]).speed != 0, "follower never moved");
          if(argc > 3) {
            picture(r, renderer, scene, world, members[0],
                    std::filesystem::path{argv[3]} / ("convoy-" + std::to_string(g) + ".ppm"));
          }
          auto const *health = world.combat().structure(members[0]);
          for(size_t part{0}; part < health->parts.size(); ++part) {
            world.combat().damage(members[0], part, 32767);
          }
          require(world.combat().unit(members[0]).destroyed, "convoy leader survived destruction test");
          auto promoted_start = scene.actors[members[1]].position;
          for(int tick{0}; tick < 120; ++tick) {
            for(auto id : members) {
              world.buildings().tick(id, 81);
            }
            world.prepare_draw();
          }
          require(scene.actors[members[1]].position != promoted_start,
                  "convoy did not promote replacement leader");
        }
        require(convoy_count == 2, "expected both C1_06 four-vehicle convoys");
        continue;
      }
      auto found = std::ranges::find_if(scene.actors, [&](auto const &a){
        return a.kind == actor_kind::structure && a.type == kind &&
               !world.combat().unit(&a - scene.actors.data()).destroyed;
      });
      require(found != scene.actors.end(), "missing armed type " + std::to_string(kind));
      auto id = size_t(found - scene.actors.begin());
      auto player = world.player();
      for(auto &a : scene.actors) {
        a.waiting = true;
      }
      auto &a{scene.actors[id]};
      a.waiting = false;
      a.heading = a.pitch = a.roll = 0;
      a.side = 1;
      auto origin = scene.actors[player].position;
      a.position = origin;
      a.position[1] -= 18000;
      a.position[2] = scene.ground.height_at(a.position[0], a.position[1]);
      int bearing = kind == 34 ? 0x1555 : 0;
      auto target = transform_point({0, 15000, 0}, rotation_transform({0, 0, int16_t(bearing)}));
      target[0] += a.position[0];
      target[1] += a.position[1];
      target[2] = a.position[2] + 1800;
      // The fixture holds the target above terrain to isolate aiming and projectile
      // delivery from a particular map's slopes and intervening building volumes.
      world.motion().place(player, target);
      scene.actors[player].waiting = false;
      scene.actors[player].side = 0;
      world.combat().refresh();
      world.combat().unit(id).contacts = {int(player)};
      auto *h = world.combat().herc(player);
      h->health.shields.front = h->health.shields.rear = 0;
      int initial_damage = world.combat().overall_damage(player);
      int node = model_part_node(*rigs[id].root, 2);
      std::optional<std::array<int16_t, 9>> before;
      if(node >= 0 && size_t(node) < rigs[id].pose->transforms().size()) {
        before = rigs[id].pose->transforms()[node].basis;
      }
      bool shot{false};
      bool posed{false};
      bool hit{false};
      rocket_input input;
      for(int tick{0}; tick < 1400 && !world.combat().unit(player).destroyed; ++tick) {
        world.buildings().tick(id, 81);
        shot |= world.ordnance().active_count() > 0;
        if(before) {
          posed |= rigs[id].pose->transforms().at(node).basis != *before;
        }
        for(auto p = world.ordnance().oldest(); p; p = world.ordnance().newer(*p)) {
          if(world.ordnance().tick(*p, 81, 1, input, target)) {
            world.ordnance().defer_remove(*p);
          }
        }
        world.prepare_draw();
        hit |= world.combat().overall_damage(player) > initial_damage;
        if(shot && hit) {
          break;
        }
      }
      if(kind == 8 || kind == 11) {
        require(posed, "animated turret pose never changed");
      }
      if(kind == 47) {
        require(world.combat().unit(scene.groups[a.group].actors.front()).kind == combat_kind::structure,
                "mobile missile fixture is no longer in a building-led group");
        require(!shot && world.combat().unit(id).target == -1 && world.buildings().vehicle(id).speed == 0,
                "parked mobile missile incorrectly activated its vehicle/weapon tick");
        std::cout << "C2_01 mobile missile remains parked and inactive in its authored building group\n";
        continue;
      }
      require(shot, "armed type " + std::to_string(kind) + " never fired");
      require(hit, "armed type " + std::to_string(kind) + " did not hit exposed HERC");
      if(kind == 34) {
        require(world.combat().unit(id).target == -1, "transport retained station target");
        for(size_t part{1}; part < world.combat().structure(id)->parts.size(); ++part) {
          world.combat().damage(id, part, 32767);
        }
        world.buildings().tick(id, 81);
        require(world.combat().unit(id).unarmed, "transport did not become disarmed when stations destroyed");
      } else {
        require(world.combat().unit(id).target == int(player), "tower did not acquire exposed HERC");
      }
      if(argc > 3) {
        picture(r, renderer, scene, world, id,
                std::filesystem::path{argv[3]} / ("armed-" + std::to_string(kind) + ".ppm"));
      }
      std::cout << "armed type " << kind << " fired; hit=" << hit
                << "; damage=" << world.combat().overall_damage(player) << '\n';
    }
    std::cout << "Live towers, transports, convoy routes and leader replacement pass\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

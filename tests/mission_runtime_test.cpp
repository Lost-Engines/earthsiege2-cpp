#include <cstdlib>
#include <iostream>
#include "render/mission_visuals.h"
#include "simulation/mission_runtime.h"
using earthsiege2::actor_kind;
using earthsiege2::binary_reader;
using earthsiege2::compile_mission;
using earthsiege2::framebuffer;
using earthsiege2::mission_compile_state;
using earthsiege2::mission_runtime;
using earthsiege2::mission_visuals;
using earthsiege2::pilot_controls;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_mission_source;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::scene_view;
using earthsiege2::transform_angles;
using earthsiege2::vec3;
namespace {
void require(bool b, std::string const &why) {
  if(!b) {
    throw std::runtime_error{why};
  }
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and squad fixture"};
    }
    resource_store resources{argv[1]};
    auto bytes = read_file(argv[2]);
    binary_reader f{bytes};
    f.take(8);
    auto blob{[&]{return f.take(f.integer<uint32_t>());}};
    blob();
    auto squad = read_squad(blob());
    size_t updates{0};
    size_t aircraft_updates{0};
    size_t rounds{0};
    for(auto name : {"train8", "c1_01", "c1_04", "c5_10", "train1"}) {
      for(bool razor : {false, true}) {
        auto members = squad.members;
        if(razor) {
          members[0].chassis = 8;
        }
        mission_compile_state compilation;
        auto compiled = compile_mission(
            read_mission_source(resources.read(std::string("msn/") + name + ".msn", program::shell)),
            resources.read(std::string("msn/") + name + ".eng", program::shell), compilation);
        scene_loader loader{resources};
        auto scene = loader.load(compiled.script, members);
        scene_renderer renderer{resources, scene};
        auto rigs = renderer.rigs(scene);
        mission_runtime world{
            resources, compiled.script, scene, rigs, members, compilation.flags, [&](size_t id){
              return renderer.replace_model(scene, id);
            }};
        mission_visuals visuals{resources};
        framebuffer image;
        auto player = world.player();
        auto start = scene.actors[player].position;
        require(world.aircraft().flies(player) == razor, "wrong player movement adapter");
        if(razor) {
          // The same real mission, with a flying player placed clear of the terrain.
          auto p = start;
          p[2] += 18000;
          world.motion().place(player, p);
          start = p;
        }
        std::vector<std::pair<size_t, vec3<int32_t>>> fliers;
        for(size_t i{0}; i < scene.actors.size(); ++i) {
          if(scene.actors[i].kind == actor_kind::flyer && !scene.actors[i].waiting) {
            fliers.push_back({i, scene.actors[i].position});
          }
        }
        for(int tick{0}; tick < 300; ++tick) {
          pilot_controls c;
          c.throttle = razor ? 0 : tick < 35 ? 128 : 0;
          c.pitch = razor ? 128 : 0;
          c.fire = tick > 50 && tick < 140;
          bool done = world.step(c);
          world.prepare_draw();
          rounds = std::max(rounds, world.ordnance().active_count());
          world.take_events();
          ++updates;
          if(tick % 60 == 59) {
            scene_view view;
            view.position = world.camera().translation;
            view.angles = transform_angles(world.camera());
            view.attached = player;
            view.projection = {9, 512, 256, {320, 240}};
            view.bounds = {0, 0, 639, 479};
            visuals.draw(image, renderer, scene, world, view);
          }
          if(done) {
            break;
          }
        }
        require(scene.actors[player].position != start, std::string(name) + " player did not move");
        for(auto const &[id, p] : fliers) {
          if(scene.actors[id].position != p) {
            ++aircraft_updates;
          }
        }
        // Freeze must keep world positions and the mission clock fixed, while the
        // pilot's control pass can still adjust the original walking throttle.
        std::vector<vec3<int32_t>> positions;
        for(auto const &a : scene.actors) {
          positions.push_back(a.position);
        }
        auto time = world.elapsed();
        world.timing.frozen = true;
        for(int tick{0}; tick < 5; ++tick) {
          world.step({});
          world.prepare_draw();
        }
        require(world.elapsed() == time, "frozen mission advanced time");
        for(size_t i{0}; i < positions.size(); ++i) {
          require(scene.actors[i].position == positions[i], "frozen actor moved");
        }
        require(world.camera().translation == world.pilot().eye().translation,
                "view detached from cockpit node");
        std::cout << name << (razor ? " Razor" : " HERC") << ": " << world.tick_count() << " ticks, "
                  << scene.actors.size() << " actors\n";
      }
    }
    require(aircraft_updates > 0, "no authored Landskimmer flight was exercised");
    require(rounds > 0, "no live shots were created");
    std::cout << updates << " complete mission updates; " << aircraft_updates
              << " moving Landskimmer starts\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

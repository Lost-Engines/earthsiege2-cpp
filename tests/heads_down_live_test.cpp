#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <set>
#include "render/cockpit_renderer.h"
#include "render/heads_down_display.h"
#include "render/scene_renderer.h"
using earthsiege2::binary_reader;
using earthsiege2::cockpit_renderer;
using earthsiege2::compile_mission;
using earthsiege2::framebuffer;
using earthsiege2::heads_down_display;
using earthsiege2::mission_compile_state;
using earthsiege2::mission_runtime;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_mission_source;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::squad_communications;
int main(int argc, char **argv) try {
  if(argc != 4) {
    throw std::runtime_error{"game, fixture and captures required"};
  }
  resource_store resources{argv[1]};
  auto data = read_file(argv[2]);
  binary_reader fixture{data};
  fixture.take(8);
  auto blob = [&]{ return fixture.take(fixture.integer<uint32_t>()); };
  blob();
  auto squad = read_squad(blob());
  while(squad.members.size() < 4) {
    auto m = squad.members.front();
    m.pilot = int16_t(squad.members.size());
    squad.members.push_back(m);
  }
  std::filesystem::path out{argv[3]};
  std::filesystem::create_directories(out);
  int pages = 0;
  std::set<std::string> models;
  for(auto name : {"c1_01", "c1_04", "c1_06", "c5_10"}) {
    mission_compile_state state;
    auto compiled = compile_mission(
        read_mission_source(resources.read(std::string("msn/") + name + ".msn", program::shell)),
        resources.read(std::string("msn/") + name + ".eng", program::shell), state);
    scene_loader loader{resources};
    auto scene = loader.load(compiled.script, squad.members);
    scene_renderer renderer{resources, scene};
    auto rigs = renderer.rigs(scene);
    mission_runtime world{resources, compiled.script, scene, rigs, squad.members, state.flags, [&](size_t i){
                            return renderer.replace_model(scene, i);
                          }};
    auto player = world.player();
    squad_communications radio{resources, scene, squad.members, player};
    for(int scheme = 0; scheme < 9; ++scheme) {
      cockpit_renderer cockpit{resources, scheme};
      heads_down_display hdd{resources, compiled.script, scene, world, radio, cockpit.layout()};
      framebuffer f;
      auto capture = [&](std::string tag){
        auto c = cockpit.draw(f, renderer.colours(), {}, 1);
        hdd.draw(f, 100);
        f.save(out / (std::string(name) + "-" + std::to_string(scheme) + "-" + tag + ".ppm"), c);
        ++pages;
      };
      capture("map");
      hdd.set_page(1);
      capture("structure");
      hdd.key(0x17, {});
      capture("internal");
      hdd.key(0x11, {});
      capture("weapons");
      if(scheme) {
        continue;
      }
      auto scale = hdd.view_state().scale;
      hdd.set_page(0);
      hdd.sensor_state(true);
      hdd.activate(7);
      if(hdd.view_state().scale != scale) {
        throw std::runtime_error{"dark HDD accepted zoom"};
      }
      capture("sensor-dark-map");
      hdd.activate(1);
      if(hdd.page() != 1) {
        throw std::runtime_error{"dark HDD rejected page switch"};
      }
      capture("sensor-dark-damage");
      hdd.set_page(0);
      hdd.sensor_state(false);
      hdd.sensor_state(false);
      if(hdd.view_state().scale != scale) {
        throw std::runtime_error{"page press failed to replace held zoom"};
      }
      hdd.sensor_state(true);
      hdd.activate(7);
      hdd.sensor_state(false);
      if(hdd.view_state().scale != scale) {
        throw std::runtime_error{"HDD press ran on wake frame"};
      }
      hdd.sensor_state(false);
      if(hdd.view_state().scale >= scale) {
        throw std::runtime_error{"HDD did not resume queued zoom"};
      }
      hdd.set_page(0);
      hdd.activate(10);
      if(hdd.pilot() != 0) {
        throw std::runtime_error{"squad seat selection"};
      }
      hdd.key(0x2e, {});
      hdd.key(0x2d, {});
      if(!world.ai().state(radio.actor(0)).policy.force_radar || hdd.pilot() != -1) {
        throw std::runtime_error{"HDD scan command"};
      }
      hdd.activate(11);
      hdd.key(0x12, {});
      hdd.activate(13);
      if(world.ai().state(radio.actor(1)).policy.force_radar) {
        throw std::runtime_error{"HDD emcon command"};
      }
      hdd.activate(12);
      hdd.key(0x22, {});
      hdd.key(0x1c, {180, 130});
      hdd.key(0x2d, {});
      if(world.ai().state(radio.actor(2)).policy.standing != 1) {
        throw std::runtime_error{"HDD map point order"};
      }
      hdd.activate(10);
      hdd.key(0x1e, {});
      hdd.key(0xe, {});
      if(hdd.pilot() != -1 || hdd.order() != -1) {
        throw std::runtime_error{"HDD cancel"};
      }
      hdd.key(0x11, {});
      for(int i = 0; i < 4; ++i) {
        hdd.activate(5);
      }
      if(hdd.page() != 1) {
        throw std::runtime_error{"damage category page"};
      }
      for(size_t id = 0; id < scene.actors.size(); ++id) {
        if(world.combat().herc(id) && models.insert(scene.actors[id].model).second) {
          world.combat().select_target(player, int(id));
          for(auto [key, tag] :
              {std::pair{0x1f, "structure"}, std::pair{0x17, "internal"}, std::pair{0x11, "weapons"}}) {
            hdd.key(key, {});
            capture("target-" + std::to_string(id) + "-" + tag);
          }
        }
      }
      world.combat().select_target(player, -1);
      capture("no-target");
    }
  }
  std::cout << pages << " heads-down pages, " << models.size()
            << " target chassis, native command receiver integration\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

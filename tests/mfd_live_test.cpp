#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <set>
#include "render/mfd_display.h"
#include "render/scene_renderer.h"
#include "simulation/mission_runtime.h"
using earthsiege2::binary_reader;
using earthsiege2::cockpit_instruments;
using earthsiege2::cockpit_renderer;
using earthsiege2::compile_mission;
using earthsiege2::framebuffer;
using earthsiege2::mfd_display;
using earthsiege2::mission_compile_state;
using earthsiege2::mission_runtime;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_mission_source;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
int main(int argc, char **argv) try {
  if(argc != 4) {
    throw std::runtime_error{"expected game, squad fixture and capture directory"};
  }
  resource_store resources{argv[1]};
  auto bytes = read_file(argv[2]);
  binary_reader f{bytes};
  f.take(8);
  auto blob = [&]{ return f.take(f.integer<uint32_t>()); };
  blob();
  auto squad = read_squad(blob());
  // The captured handoff seats only the player. Add three owned squadmates
  // using that valid loadout so broadcast and command integration are exercised.
  for(int pilot = 1; squad.members.size() < 4; ++pilot) {
    auto member = squad.members.front();
    member.pilot = int16_t(pilot);
    squad.members.push_back(member);
  }
  std::filesystem::create_directories(argv[3]);
  std::set<std::string> rendered;
  size_t pages = 0, rotating_maps = 0;
  for(auto name : {"c1_01", "c1_04", "c1_06", "c5_10"}) {
    mission_compile_state compilation;
    auto compiled = compile_mission(
        read_mission_source(resources.read(std::string("msn/") + name + ".msn", program::shell)),
        resources.read(std::string("msn/") + name + ".eng", program::shell), compilation);
    scene_loader loader{resources};
    auto scene = loader.load(compiled.script, squad.members);
    scene_renderer renderer{resources, scene};
    auto rigs = renderer.rigs(scene);
    mission_runtime world{
        resources, compiled.script, scene, rigs, squad.members, compilation.flags, [&](size_t id){
          return renderer.replace_model(scene, id);
        }};
    auto player = world.player();
    auto &combat = world.combat();
    auto *herc = combat.herc(player);
    cockpit_renderer cockpit{resources, herc->profile().field(80)};
    cockpit_instruments instruments{resources};
    mfd_display display{resources, compiled.script, scene, squad.members, player};
    framebuffer image;
    uint32_t now = 100;
    display.set_mode(2);
    display.draw(image, cockpit.layout(), scene, combat, instruments, 0, now);
    image.save(std::filesystem::path(argv[3]) / (std::string(name) + "-nav-map.ppm"), renderer.colours());
    auto map_before = std::vector<uint8_t>(image.pixels().begin(), image.pixels().end());
    scene.actors[player].heading = int16_t(uint16_t(scene.actors[player].heading) + 16384);
    display.draw(image, cockpit.layout(), scene, combat, instruments, 0, ++now);
    rotating_maps += !std::ranges::equal(map_before, image.pixels());
    scene.actors[player].heading = int16_t(uint16_t(scene.actors[player].heading) - 16384);
    for(size_t id = 0; id < scene.actors.size(); ++id) {
      auto const &actor = scene.actors[id];
      combat.select_target(player, int(id));
      display.set_mode(4);
      image.clear();
      display.draw(image, cockpit.layout(), scene, combat, instruments, 0, now);
      now += 31;
      ++pages;
      auto identity = actor.model + ":" + std::to_string(actor.type);
      if(rendered.insert(identity).second) {
        image.save(std::filesystem::path(argv[3]) / (std::string(name) + "-" + std::to_string(id) + ".ppm"),
                   renderer.colours());
      }
    }
    // Keep the initial squad roster even after a member is destroyed.
    display.set_mode(0);
    for(size_t i = 0; i < scene.groups[scene.actors[player].group].actors.size() + 1; ++i) {
      display.draw(image, cockpit.layout(), scene, combat, instruments, 0, now);
      now += 31;
      display.select();
    }
    combat.select_target(player, -1);
    display.set_mode(1);
    display.draw(image, cockpit.layout(), scene, combat, instruments, 0, ++now);
    image.save(std::filesystem::path(argv[3]) / (std::string(name) + "-flash-comm.ppm"), renderer.colours());
    auto const &members = scene.groups.at(scene.actors[player].group).actors;
    if(members.size() > 1) {
      if(!world.ai().broadcast_command(4)) {
        throw std::runtime_error{"squad refused active radar"};
      }
      for(auto id : members) {
        if(id != player && (!world.ai().state(id).policy.force_radar || !combat.herc(id)->health.radar)) {
          throw std::runtime_error{"radar command not published to squad"};
      }
        }
      if(!world.ai().broadcast_command(7)) {
        throw std::runtime_error{"squad refused passive radar"};
      }
      for(auto id : members) {
        if(id != player && (world.ai().state(id).policy.force_radar || combat.herc(id)->health.radar)) {
          throw std::runtime_error{"passive command not published to squad"};
      }
        }
      if(!world.ai().broadcast_command(5)) {
        throw std::runtime_error{"squad refused fire at will"};
      }
      for(auto id : members) {
        if(id != player && !world.ai().state(id).fire_at_will) {
          throw std::runtime_error{"fire at will not retained"};
      }
        }
      if(!world.ai().broadcast_command(8)) {
        throw std::runtime_error{"squad refused hold fire"};
      }
      for(auto id : members) {
        if(id != player && world.ai().state(id).fire_at_will) {
          throw std::runtime_error{"hold fire not retained"};
      }
        }
      auto id = *std::ranges::find_if(members, [&](size_t value){ return value != player; });
      auto destination = scene.actors[id].position;
      destination[0] += 100000;
      if(!world.ai().send_command(id, {14, player, destination, -1}) ||
         world.ai().state(id).policy.standing != 1 || world.ai().state(id).destination[0] != destination[0]) {
        throw std::runtime_error{"gridpoint command not installed"};
      }
      if(!world.ai().broadcast_command(3) || world.ai().state(id).policy.standing != 0) {
        throw std::runtime_error{"join command did not clear gridpoint order"};
      }
    }
    display.set_mode(4);
    display.draw(image, cockpit.layout(), scene, combat, instruments, 0, now);
  }
  if(rotating_maps < 2) {
    throw std::runtime_error{"navigation maps did not turn with the player"};
  }
  if(rendered.size() < 20) {
    throw std::runtime_error{"too few distinct live target resources exercised"};
  }
  std::cout << pages << " live target pages, " << rendered.size() << " distinct resource bindings\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

#include "render/mfd_display.h"
#include "render/scene_renderer.h"
#include "simulation/mission_runtime.h"
#include <algorithm>
#include <iostream>
#include <set>
using namespace earthsiege2;
int main(int argc, char **argv) try {
  if(argc != 4)
    throw std::runtime_error{"expected game, squad fixture and capture directory"};
  resource_store resources{argv[1]};
  auto bytes = read_file(argv[2]);
  binary_reader f{bytes};
  f.take(8);
  auto blob = [&] { return f.take(f.integer<uint32_t>()); };
  blob();
  auto squad = read_squad(blob());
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
        resources, compiled.script, scene, rigs, squad.members, compilation.flags, [&](size_t id) {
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
      if(rendered.insert(identity).second)
        image.save(std::filesystem::path(argv[3]) / (std::string(name) + "-" + std::to_string(id) + ".ppm"),
                   renderer.colours());
    }
    // Keep the initial squad roster even after a member is destroyed.
    display.set_mode(0);
    for(size_t i = 0; i < scene.groups[scene.actors[player].group].actors.size() + 1; ++i) {
      display.draw(image, cockpit.layout(), scene, combat, instruments, 0, now);
      now += 31;
      display.select();
    }
    combat.select_target(player, -1);
    display.set_mode(4);
    display.draw(image, cockpit.layout(), scene, combat, instruments, 0, now);
  }
  if(rotating_maps < 2)
    throw std::runtime_error{"navigation maps did not turn with the player"};
  if(rendered.size() < 20)
    throw std::runtime_error{"too few distinct live target resources exercised"};
  std::cout << pages << " live target pages, " << rendered.size() << " distinct resource bindings\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return 1;
}

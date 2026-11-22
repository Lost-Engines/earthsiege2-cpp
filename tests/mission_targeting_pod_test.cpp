#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/mfd_display.h"
#include "render/mission_visuals.h"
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
namespace {
void require(bool v, std::string const &s) {
  if(!v) {
    throw std::runtime_error{s};
  }
}
} // anonymous namespace
int main(int argc, char **argv) try {
  if(argc != 4) {
    throw std::runtime_error{"game, squad fixture and capture directory required"};
  }
  resource_store r{argv[1]};
  auto raw = read_file(argv[2]);
  binary_reader f{raw};
  f.take(8);
  auto blob = [&]{ return f.take(f.integer<uint32_t>()); };
  blob();
  auto squad = read_squad(blob());
  mission_compile_state compilation;
  auto c = compile_mission(read_mission_source(r.read("msn/train8.msn", program::shell)),
                           r.read("msn/train8.eng", program::shell), compilation);
  scene_loader loader{r};
  auto scene = loader.load(c.script, squad.members);
  scene_renderer renderer{r, scene};
  auto rigs = renderer.rigs(scene);
  mission_runtime world{r, c.script, scene, rigs, squad.members, compilation.flags, [&](size_t id){
                          return renderer.replace_model(scene, id);
                        }};
  auto player = world.player();
  auto &combat = world.combat();
  auto &h = *combat.herc(player);
  auto at = std::ranges::find_if(combat.ordered_units(),
                                 [&](auto const &u){ return u.side == 1 && combat.herc(u.id); });
  require(at != combat.ordered_units().end(), "no hostile HERC");
  int target = int(at->id);
  auto &other = *combat.herc(target);
  auto &pod = h.weapons.back();
  pod.id = 29;
  pod.destroyed = false;
  pod.cached_damage = 0;
  scene.actors[target].position = scene.actors[player].position;
  scene.actors[target].position[1] += 10000;
  combat.refresh();
  // This frozen fixture bypasses detection; seed the contact needed to keep
  // the cockpit selection valid while exercising component-lock behaviour.
  combat.unit(player).contacts.push_back(target);
  world.timing.frozen = true;
  // Select through the cockpit and complete its publication pass. Directly
  // changing the HERC target bypasses the independently retained UI selection.
  auto select = [&](int id){
    world.select_player_target(id);
    world.step({});
    world.prepare_draw();
  };
  select(target);
  world.step({});
  require(world.target_component().has_value(), "nearby HERC has no component lock");
  auto selected = *world.target_component();
  require(world.target_point() == combat.component_point(target, size_t(selected)),
          "HUD point misses selected component");
  std::vector<int> visited{selected};
  for(int i = 0; i < 7; ++i) {
    world.cycle_target_component();
    world.step({});
    require(world.target_component().has_value(), "cycle lost intact lock");
    visited.push_back(*world.target_component());
  }
  require(std::ranges::any_of(visited, [&](int v){ return v != selected; }), "Tab did not change component");
  auto origin = scene.actors[player].position;
  scene.actors[target].position = origin;
  scene.actors[target].position[1] += 30000;
  combat.refresh();
  world.step({});
  require(!world.target_component() && world.target_point() == combat.target_point(target),
          "180 metre gate is not exclusive");
  scene.actors[target].position[1] -= 1;
  combat.refresh();
  world.step({});
  require(world.target_component().has_value(), "just inside range lost lock");
  selected = *world.target_component();
  other.health.components.active[selected] = 0;
  world.step({});
  require(world.target_component() && *world.target_component() != selected,
          "destroyed part was not skipped");
  pod.cached_damage = 105;
  world.step({});
  require(world.target_component().has_value(), "decay hid component one frame too early");
  world.step({});
  require(!world.target_component(), "damaged pod did not expire");
  world.cycle_target_component();
  world.step({});
  require(world.target_component().has_value(), "Tab failed to re-acquire damaged pod");
  pod.cached_damage = 155;
  world.step({});
  require(!world.target_component(), "disabled pod still selects component");
  pod.cached_damage = 0;
  world.step({});
  require(world.target_component().has_value(), "repaired pod did not recover");
  int retained = *world.target_component();
  select(-1);
  world.step({});
  require(!world.target_component(), "cleared target remains selected");
  select(target);
  world.step({});
  require(world.target_component() == retained, "target reset lost retained component id");
  cockpit_renderer cockpit{r, h.profile().field(80)};
  cockpit_instruments instruments{r};
  mfd_display mfd{r, c.script, scene, squad.members, player};
  mfd.set_mode(4);
  mfd.target_component = world.target_component();
  framebuffer frame;
  auto colours = cockpit.draw(frame, renderer.colours(), {0, 1024, 1024, 0, 0, 0});
  mfd.draw(frame, cockpit.layout(), scene, combat, instruments, 0, 100);
  std::filesystem::create_directories(argv[3]);
  frame.save(std::filesystem::path(argv[3]) / "component.ppm", colours);
  std::fill(other.health.components.active.begin(), other.health.components.active.end(), 0);
  world.step({});
  require(world.target_component() == -1 && world.target_point() == scene.actors[target].position,
          "empty target did not fall back to origin");
  world.step({});
  require(!world.target_component(), "empty target retained lock");
  pod.destroyed = true;
  world.cycle_target_component();
  world.step({});
  require(!world.target_component(), "destroyed pod still active");
  std::cout << "live pod cycling, strict range, part loss, damage decay, reselection and MFD paint pass\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

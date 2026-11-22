#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/mfd_display.h"
#include "render/mission_visuals.h"
using earthsiege2::ammunition_kind;
using earthsiege2::binary_reader;
using earthsiege2::cockpit_instruments;
using earthsiege2::cockpit_renderer;
using earthsiege2::compile_mission;
using earthsiege2::framebuffer;
using earthsiege2::mfd_display;
using earthsiege2::missile_camera_picture;
using earthsiege2::mission_compile_state;
using earthsiege2::mission_runtime;
using earthsiege2::mission_visuals;
using earthsiege2::pilot_controls;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_mission_source;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::rocket_input;
using earthsiege2::rocket_state;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::scene_view;
using earthsiege2::shot_kind;
using earthsiege2::shot_request;
using earthsiege2::transform_angles;
namespace {
void require(bool ok, std::string const &why) {
  if(!ok) {
    throw std::runtime_error{why};
  }
}
} // anonymous namespace
int main(int argc, char **argv) try {
  if(argc != 4) {
    throw std::runtime_error{"game, squad fixture and capture directory required"};
  }
  resource_store resources{argv[1]};
  auto bytes = read_file(argv[2]);
  binary_reader f{bytes};
  f.take(8);
  auto blob = [&]{ return f.take(f.integer<uint32_t>()); };
  blob();
  auto squad = read_squad(blob());
  auto &member = squad.members.front();
  for(size_t i = 0; i < member.weapons.size(); ++i) {
    if(member.weapons[i] > 0 && member.weapons[i] != 27) {
      member.weapons[i] = 13;
      member.ammunition[i] = 3;
    }
  }
  mission_compile_state compilation;
  auto compiled = compile_mission(read_mission_source(resources.read("msn/train8.msn", program::shell)),
                                  resources.read("msn/train8.eng", program::shell), compilation);
  scene_loader loader{resources};
  auto scene = loader.load(compiled.script, squad.members);
  scene_renderer renderer{resources, scene};
  auto rigs = renderer.rigs(scene);
  mission_runtime world{
      resources, compiled.script, scene, rigs, squad.members, compilation.flags, [&](size_t id){
        return renderer.replace_model(scene, id);
      }};
  auto player = world.player();
  auto &h = *world.combat().herc(player);
  auto &ordnance = world.ordnance();
  require(h.power.selected >= 0, "no selected launcher");
  auto slot = size_t(h.power.selected);
  require(ammunition_kind(h.weapons[slot], world.combat().catalog.projectiles) == 3, "not EO");
  int ammo = h.weapons[slot].rounds;
  cockpit_renderer cockpit{resources, h.profile().field(80)};
  cockpit_instruments instruments{resources};
  mfd_display mfd{resources, compiled.script, scene, squad.members, player};
  mission_visuals visuals{resources};
  mfd.render_missile = [&](framebuffer &target, missile_camera_picture const &p){
    scene_view view;
    view.position = p.position;
    view.angles = p.angles;
    view.projection = {7, 128, 256, {(target.width() - 1) / 2, (target.height() - 1) / 2}};
    view.bounds = {0, 0, target.width() - 1, target.height() - 1};
    view.sky = view.terrain_textures = false;
    visuals.draw(target, renderer, scene, world, view);
  };
  std::filesystem::create_directories(argv[3]);
  auto capture = [&](std::string const &name){
    world.prepare_draw();
    framebuffer frame;
    scene_view v;
    v.position = world.camera().translation;
    v.angles = transform_angles(world.camera());
    v.projection = cockpit.projection();
    v.bounds = cockpit.viewport();
    v.attached = player;
    visuals.draw(frame, renderer, scene, world, v);
    auto colours = cockpit.draw(frame, renderer.colours(),
                                {int(h.power.pool) * 1024 / 10000, 1024, 1024, 0,
                                 scene.actors[player].heading, world.pilot().turret().twist});
    instruments.console(frame, cockpit.layout(), h, world.combat().catalog);
    mfd.synchronize(true);
    mfd.missile.tracked = ordnance.missile().has_value();
    mfd.missile.live = ordnance.missile_live();
    mfd.missile.strike = ordnance.missile_strike;
    mfd.missile.ammunition = h.weapons[slot].rounds > 0;
    mfd.missile.locked = h.power.lamp;
    if(mfd.missile.live) {
      auto const &s = std::get<rocket_state>(ordnance.entry(*ordnance.missile()).state);
      mfd.missile.position = s.position;
      mfd.missile.angles = s.angles;
    }
    mfd.draw(frame, cockpit.layout(), scene, world.combat(), instruments, world.pilot().turret().twist,
             uint32_t(world.elapsed()) >> 5);
    ordnance.missile_strike = mfd.missile.strike;
    if(!mfd.missile.tracked) {
      ordnance.release_camera();
    }
    frame.save(std::filesystem::path(argv[3]) / (name + ".ppm"), colours);
  };
  capture("ready");
  require(mfd.mode() == 5, "automatic camera selection");
  pilot_controls input;
  input.fire = true;
  require(!world.step(input), "mission ended on launch");
  require(ordnance.missile_live(), "launcher did not create a tracked missile");
  require(world.missile_driving(), "launch did not transfer input");
  auto id = *ordnance.missile();
  auto first = std::get<rocket_state>(ordnance.entry(id).state);
  int16_t heading = scene.actors[player].heading;
  input.turn = 256;
  input.throttle = 128;
  for(int i = 0; i < 8; ++i) {
    require(!world.step(input), "mission ended while guiding");
    require(ordnance.missile_live(), "missile ended before guidance check");
  }
  auto guided = std::get<rocket_state>(ordnance.entry(id).state);
  require(guided.position != first.position && guided.angles[2] != first.angles[2] &&
              guided.angles[0] != first.angles[0],
          "guidance axes did not move missile");
  require(scene.actors[player].heading == heading, "missile steering reached player steering");
  require(h.weapons[slot].rounds == ammo - 1, "held missile trigger fired additional rounds");
  capture("guided");
  input = {};
  world.step(input);
  auto released = std::get<rocket_state>(ordnance.entry(id).state);
  require(released.subtype == 0 && released.target == -1, "release did not make missile unguided");
  require(world.missile_driving(), "release tick lost its guidance flag early");
  world.step(input);
  require(!world.missile_driving(), "guidance flag stayed set after release");
  require(std::get<rocket_state>(ordnance.entry(id).state).angles == released.angles,
          "released round kept steering");
  capture("released");
  mfd.set_mode(4);
  mfd.synchronize(true);
  require(mfd.mode() == 4 && mfd.holds_missile(), "manual display choice while guiding");
  mfd.synchronize(false);
  require(mfd.mode() == 3 && !mfd.holds_missile(), "previous scanner mode not restored");
  // Only the current camera round may raise the impact flash. Fly an older
  // player round into the ground while a newer round remains aloft.
  shot_request shot;
  shot.kind = shot_kind::rocket;
  shot.owner = int(player);
  shot.subtype = 0;
  shot.frame.translation = scene.actors[player].position;
  shot.frame.translation[0] += 30000;
  shot.frame.translation[1] += 30000;
  shot.frame.translation[2] =
      scene.ground.height_at(shot.frame.translation[0], shot.frame.translation[1]) + 10;
  shot.angles = {-16384, 0, 0};
  shot.speed = 8000;
  std::array shots{shot};
  ordnance.fire(shots);
  auto older = *ordnance.missile();
  shots[0].frame.translation[2] += 40000;
  shots[0].angles = {0, 0, 0};
  ordnance.fire(shots);
  auto newer = *ordnance.missile();
  rocket_input steering;
  ordnance.missile_strike = false;
  require(ordnance.tick(older, 81, 1, steering, world.camera().translation),
          "older rocket did not hit ground");
  require(!ordnance.missile_strike && ordnance.missile() == newer,
          "older rocket stole camera or flashed impact");
  ordnance.defer_remove(older);
  shots[0] = shot;
  shots[0].subtype = 3;
  ordnance.fire(shots);
  auto impacting = *ordnance.missile();
  steering.held = true;
  require(ordnance.tick(impacting, 81, 1, steering, world.camera().translation),
          "guided rocket did not hit ground");
  require(ordnance.missile_strike && ordnance.trigger_latched && !steering.held,
          "impact did not flash and latch trigger");
  ordnance.defer_remove(impacting);
  ordnance.flush();
  require(ordnance.missile().has_value() && !ordnance.missile_live(),
          "impact discarded camera before flash could complete");
  input = {};
  input.fire = true;
  int before = h.weapons[slot].rounds;
  world.step(input);
  require(h.weapons[slot].rounds == before && ordnance.trigger_latched,
          "held trigger re-fired after missile impact");
  input.fire = false;
  world.step(input);
  require(!ordnance.trigger_latched, "release did not clear impact trigger latch");
  std::cout << "Live EO launch, two-axis guidance, trigger consumption, release, camera render and display "
               "restoration pass\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

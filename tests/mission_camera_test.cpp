#include <cstdlib>
#include <iostream>
#include "render/mission_camera.h"
#include "render/mission_visuals.h"
using earthsiege2::binary_reader;
using earthsiege2::compile_mission;
using earthsiege2::framebuffer;
using earthsiege2::mission_camera;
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
namespace {
void require(bool b, std::string const &why) {
  if(!b) {
    throw std::runtime_error{why};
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
  while(squad.members.size() < 4) {
    auto copy = squad.members[0];
    copy.pilot = int16_t(squad.members.size());
    squad.members.push_back(copy);
  }
  mission_compile_state compile;
  auto c = compile_mission(read_mission_source(r.read("msn/train8.msn", program::shell)),
                           r.read("msn/train8.eng", program::shell), compile);
  scene_loader loader{r};
  auto scene = loader.load(c.script, squad.members);
  scene_renderer renderer{r, scene};
  auto rigs = renderer.rigs(scene);
  mission_runtime world{r, c.script, scene, rigs, squad.members, compile.flags, [&](size_t id){
                          return renderer.replace_model(scene, id);
                        }};
  mission_camera camera{scene, world};
  auto player = world.player();
  camera.chase();
  require(!camera.external(), "chase ignored history gate");
  camera.enter();
  require(camera.external() && camera.camera_control() && camera.viewed() == player, "outside entry");
  for(int i = 0; i < 12; ++i) {
    pilot_controls input;
    input.turn = 128;
    input.throttle = -128;
    input.fire = true;
    camera.input(input);
    require(!input.turn && !input.throttle && !input.fire, "camera input reached player");
    camera.tick(81);
  }
  pilot_controls lever{128, -128, 128, 192, true};
  camera.input(lever, true);
  require(!lever.turn && !lever.throttle && !lever.twist && !lever.fire && lever.pitch == 192,
          "camera control lost the original throttle/hat pitch exception");
  auto saved = camera.current();
  require(saved.orbit[2] != 0 && saved.distance >= 2500, "orbit did not move");
  camera.next();
  require(camera.viewed() != player && camera.camera_control(), "squad view selection");
  camera.toggle_control();
  require(camera.camera_control(), "another squadmate gained player controls");
  auto mate = camera.viewed();
  for(int i = 0; i < 4 && camera.viewed() != player; ++i) {
    camera.next();
  }
  require(camera.viewed() == player && !camera.camera_control(), "player control preference not retained");
  require(camera.current().orbit == saved.orbit && camera.current().distance == saved.distance,
          "player orbit was reset");
  pilot_controls input;
  input.turn = 128;
  input.fire = true;
  camera.input(input);
  require(input.turn == 128 && input.fire, "player controls swallowed");
  camera.leave();
  require(!camera.external(), "cockpit return");
  camera.enter();
  camera.toggle_control();
  camera.next();
  require(camera.viewed() == mate, "squad order changed");
  camera.leave();
  camera.enter();
  require(camera.viewed() == mate, "chosen squadmate lost on cockpit return");
  auto retained = camera.current();
  auto preview = camera.preferences_camera();
  auto initial_preview = preview;
  for(int i = 0; i < 12; ++i) {
    camera.preview_tick(preview);
  }
  require(preview.orbit != initial_preview.orbit, "preferences preview did not orbit");
  require(camera.mode() == 3 && camera.viewed() == mate && camera.camera_control(),
          "preferences preview changed view ownership");
  require(camera.current().position == retained.position && camera.current().angles == retained.angles &&
              camera.current().orbit == retained.orbit && camera.current().rates == retained.rates &&
              camera.current().distance == retained.distance,
          "preferences preview changed retained camera");
  camera.chase();
  require(camera.mode() == 3, "retail orbit-to-chase no-op changed");
  camera.free();
  require(camera.mode() == 1 && camera.current().mode == 0, "free view");
  auto before = camera.current().position;
  for(int i = 0; i < 5; ++i) {
    pilot_controls fly;
    fly.throttle = -128;
    fly.fire = true;
    camera.input(fly);
    camera.tick(81);
  }
  require(camera.current().position != before, "free camera did not translate");
  camera.leave();
  for(int i = 0; i < 50; ++i) {
    camera.tick(81);
    camera.frame_presented();
  }
  camera.chase();
  require(camera.mode() == 4 && !camera.camera_control(), "chase did not open after trail filled");
  camera.tick(81);
  require(camera.current().position == scene.actors[player].position,
          "stationary chase did not follow origin");
  camera.leave();
  camera.enter();
  // The original camera gate skips absolute lever sampling, and skips the
  // firing receiver rather than submitting a released trigger to it.
  world.timing.frozen = true;
  world.pilot().throttle_mode = 1;
  world.motion().walker(player)->state().throttle = 400;
  pilot_controls held; held.fire = true; held.throttle = -256;
  camera.input(held, true);
  require(held.camera && !held.fire, "camera input ownership was lost");
  world.step(held);
  require(world.motion().walker(player)->state().throttle == 400,
          "camera sampled the absolute throttle lever");
  world.timing.frozen = false;
  world.pilot().throttle_mode = 0;
  world.motion().walker(player)->state().throttle = 0;
  camera.death(false);
  auto dying = camera.current();
  camera.leave();
  camera.next();
  camera.toggle_control();
  camera.free();
  require(camera.locked() && camera.mode() == 3 && camera.viewed() == player, "death camera was interrupted");
  camera.tick(81);
  require(camera.current().orbit != dying.orbit, "death orbit did not animate");
  std::filesystem::create_directories(argv[3]);
  framebuffer frame;
  mission_visuals visuals{r};
  scene_view view;
  view.position = camera.current().position;
  view.angles = camera.current().angles;
  view.bounds = {0, 0, 639, 389};
  view.projection = {9, 256, 256, {320, 180}};
  visuals.draw(frame, renderer, scene, world, view);
  frame.save(std::filesystem::path(argv[3]) / "walker-death.ppm", renderer.colours());
  std::cout << "external camera controls, per-squad retention, free/chase and locked death orbit pass\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

#include <cstdlib>
#include <iostream>
#include <set>
#include "render/cockpit_renderer.h"
#include "render/scene_renderer.h"
#include "render/squad_communications.h"
#include "simulation/mission_runtime.h"
using earthsiege2::binary_reader;
using earthsiege2::bitmap;
using earthsiege2::cockpit_renderer;
using earthsiege2::combat_event_kind;
using earthsiege2::compile_mission;
using earthsiege2::framebuffer;
using earthsiege2::mission_compile_state;
using earthsiege2::mission_runtime;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_mission_source;
using earthsiege2::read_squad;
using earthsiege2::read_string_groups;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::squad_communications;
int main(int argc, char **argv) try {
  if(argc != 4) {
    throw std::runtime_error{"game, squad fixture and captures required"};
  }
  resource_store resources{argv[1]};
  auto data = read_file(argv[2]);
  binary_reader f{data};
  f.take(8);
  auto blob{[&]{return f.take(f.integer<uint32_t>());}};
  blob();
  auto squad = read_squad(blob());
  for(int pilot : {1, 13, 25}) {
    auto member = squad.members.front();
    member.pilot = pilot;
    squad.members.push_back(member);
  }
  mission_compile_state compilation;
  auto compiled = compile_mission(read_mission_source(resources.read("msn/c1_01.msn", program::shell)),
                                  resources.read("msn/c1_01.eng", program::shell), compilation);
  scene_loader loader{resources};
  auto scene = loader.load(compiled.script, squad.members);
  scene_renderer renderer{resources, scene};
  auto rigs = renderer.rigs(scene);
  mission_runtime world{
      resources, compiled.script, scene, rigs, squad.members, compilation.flags, [&](size_t id){
        return renderer.replace_model(scene, id);
      }};
  auto player = world.player();
  cockpit_renderer cockpit{resources, world.combat().herc(player)->profile().field(80)};
  std::vector<int> actors;
  for(auto id : scene.groups[scene.actors[player].group].actors) {
    if(id != player) {
      actors.push_back(int(id));
    }
  }
  if(actors.size() != 3) {
    throw std::runtime_error{"three seated pilots required"};
  }
  std::filesystem::create_directories(argv[3]);
  int replies{0};
  int instructions{0};
  int screams{0};
  std::set<std::string> voices;
  auto capture{[&](squad_communications const &radio, std::string const &name){
    framebuffer frame;
    frame.clear(17);
    auto palette = cockpit.draw(frame, renderer.colours(), {});
    radio.draw_transmission(frame, cockpit.layout());
    radio.draw_caption(frame, cockpit.layout());
    frame.save(std::filesystem::path(argv[3]) / (name + ".ppm"), palette);
  }};
  for(int slot{0}; slot < 3; ++slot) {
    squad_communications radio{resources, scene, squad.members, player};
    uint32_t now{100};
    std::vector<std::string> spoken;
    radio.speak = [&](auto const &name){
      if(!resources.find(name)) {
        throw std::runtime_error{"missing squad voice " + name};
      }
      spoken.push_back(name);
      voices.insert(name);
    };
    std::set<int> ids;
    for(auto const &group : read_string_groups(resources.read("str/pilot1.str"))) {
      for(auto const &s : group) {
        ids.insert(s.attributes[0]);
      }
    }
    ids.erase(37);
    for(int id : ids) {
      size_t before = spoken.size();
      radio.post(id, actors[slot], now);
      bool talking{false};
      bool caption{false};
      bool opening{false};
      bool closing{false};
      for(int tick{0}; tick < 4000; ++tick) {
        radio.update(++now, world.combat());
        auto const &b{radio.radio.boxes[slot]};
        opening |= b.phase == 1;
        closing |= b.phase == 3;
        caption |= radio.port.shown;
        if(b.phase == 2 && radio.transmission().image) {
          talking = true;
          if(id == 30) {
            capture(radio, "pilot-" + std::to_string(slot));
          }
        }
        if(radio.port.queued().empty() && radio.radio.speaker < 0 && b.phase == 0) {
          break;
        }
      }
      if(!opening || !closing || !talking || !caption || spoken.size() != before + 1 ||
         !radio.port.queued().empty()) {
        throw std::runtime_error{"incomplete reply slot " + std::to_string(slot) + " id " +
                                 std::to_string(id)};
      }
      ++replies;
    }
    radio.post(37, actors[slot], now);
    world.combat().unit(actors[slot]).destroyed = true;
    std::set<bitmap const *> scream_images;
    for(int tick{0}; tick < 4000; ++tick) {
      radio.update(++now, world.combat());
      auto const &b{radio.radio.boxes[slot]};
      if(b.phase == 2 && radio.transmission().image) {
        scream_images.insert(radio.transmission().image);
      }
      if(b.comms_out && radio.port.queued().empty()) {
        radio.update(++now, world.combat());
        break;
      }
    }
    if(!radio.radio.boxes[slot].comms_out || radio.radio.boxes[slot].phase != 1 ||
       !radio.port.queued().empty()) {
      throw std::runtime_error{"scream did not latch comms out"};
    }
    if(scream_images.size() < 2) {
      throw std::runtime_error{"death portrait did not flicker"};
    }
    world.combat().unit(actors[slot]).destroyed = false;
    ++screams;
  }
  // A subtitle may yield before its portrait finishes. The old portrait must
  // never ready or cancel the new queue entry, and both timelines must finish.
  {
    squad_communications radio{resources, scene, squad.members, player};
    int spoken{0};
    radio.speak = [&](auto const &){++spoken;};
    radio.post(30, actors[0], 0);
    radio.post(30, actors[1], 0);
    for(uint32_t now{1}; now < 2000; ++now) {
      radio.update(now, world.combat());
    }
    if(spoken != 2 || !radio.port.queued().empty() || radio.radio.boxes[0].phase != 0 ||
       radio.radio.boxes[1].phase != 0) {
      throw std::runtime_error{"overlapping replies did not complete independently"};
    }
  }
  for(int training{1}; training <= 4; ++training) {
    squad_communications radio{resources, scene, squad.members, player, training};
    uint32_t now{100};
    std::vector<std::string> spoken;
    radio.speak = [&](auto const &name){
      if(resources.loose_file(name).empty()) {
        throw std::runtime_error{"missing instructor voice " + name};
      }
      spoken.push_back(name);
    };
    std::set<int> ids;
    for(auto const &g : read_string_groups(resources.read("str/command" + std::to_string(training) + ".str"))) {
      for(auto const &s : g) {
        ids.insert(s.attributes[0]);
      }
    }
    for(int id : ids) {
      auto before = spoken.size();
      radio.post(id, -1, now);
      bool shown{false};
      for(int tick{0}; tick < 20000; ++tick) {
        radio.update(++now, world.combat());
        if(radio.port.shown) {
          shown = true;
          if(tick == 2 && id == 0) {
            capture(radio, "training-" + std::to_string(training));
          }
        }
        if(radio.port.queued().empty()) {
          break;
        }
      }
      if(!shown || spoken.size() != before + 1 || !radio.port.queued().empty()) {
        throw std::runtime_error{"incomplete training instruction"};
      }
      ++instructions;
    }
    radio.mode = 1;
    radio.post(*ids.begin(), -1, now);
    radio.update(++now, world.combat());
    radio.update(++now, world.combat());
    if(!radio.port.shown || !radio.port.suppressed) {
      throw std::runtime_error{"training voice-only state wrong"};
    }
  }
  squad_communications hq{resources, scene, squad.members, player};
  hq.handle({combat_event_kind::message, -1, 1, 1}, 0);
  hq.update(1, world.combat());
  hq.update(2, world.combat());
  if(!hq.port.shown || hq.transmission().image) {
    throw std::runtime_error{"HQ message missing or opened pilot video"};
  }
  capture(hq, "headquarters");
  std::cout << replies << " squad replies, " << screams << " death screams, " << voices.size()
            << " voice paths, " << instructions << " instructor messages and HQ rendered\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

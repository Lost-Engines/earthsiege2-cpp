#include <cstdlib>
#include <iostream>
#include "platform/mission_window.h"
#include "simulation/fixed_math.h"
#include "support/mission_snapshot.h"
using earthsiege2::binary_reader;
using earthsiege2::default_options;
using earthsiege2::device_input;
using earthsiege2::fast_distance;
using earthsiege2::mission_probe;
using earthsiege2::mission_runtime;
using earthsiege2::mission_scene;
using earthsiege2::play_mission;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_mission_script;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::vec3;
using earthsiege2::window;
using earthsiege2::wrap_word;
namespace {
void require(bool value, std::string const &message) {
  if(!value) {
    throw std::runtime_error{message};
  }
}
} // anonymous namespace
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"expected resources and original mission-motion fixture"};
  }
  resource_store resources{argv[1]};
  auto raw = read_file(argv[2]);
  binary_reader f{raw};
  f.take(8);
  auto blob = [&]{ return f.take(f.integer<uint32_t>()); };
  auto script = read_mission_script(blob());
  auto squad = read_squad(blob());
  script.header[6] = 0;                                                        // Exercise real diagnostic damage without player protection.
  std::array<int16_t, 1000> flags{};
  std::array<int16_t, 44> commands{};
  commands[0] = 0x21f;                                                         // Freeze through the primary command dispatcher.
  commands[1] = 0x248;
  commands[3] = 0x44b;
  commands[5] = 0x603;
  commands[6] = 0x248;
  commands[8] = 0x620;
  for(size_t i = 9; i < 38; ++i) {
    commands[i] = 0x634;
  }
  commands[39] = 0x620;                                                        // Component 29 is outside this HERC's array.
  commands[40] = 0x24e;
  commands[42] = 0x21f;
  std::vector<earthsiege2::fixture::mission_snapshot> baseline;
  for(int mode = 0; mode < 3; ++mode) {
    size_t observed{};
    vec3<int32_t> previous_position{};
    int16_t previous_heading{};
    std::vector<int16_t> previous_health;
    random_state::state previous_random{};
    mission_probe probe;
    probe.input = [&](uint64_t tick){
      device_input input;
      input.delta = 81;
      input.command = mode ? commands.at(tick) : 0;
      return input;
    };
    probe.tick = [&](mission_scene const &scene, mission_runtime &world, device_input const &, bool ended, int){
      require(!ended, "developer input unexpectedly ended the mission");
      auto tick = world.tick_count();
      ++observed;
      if(mode < 2) {
        auto snapshot = earthsiege2::fixture::capture_mission(scene, world);
        if(!mode) {
          baseline.push_back(std::move(snapshot));
        } else {
          require(snapshot == baseline.at(tick), "disabled developer input changed simulation at " + std::to_string(tick));
        }
        return;
      }
      auto id = world.player();
      auto const &actor = scene.actors[id];
      auto const &walking = world.motion().walker(id)->state();
      auto const &health = world.combat().herc(id)->health.components;
      require(actor.position == walking.position && actor.heading == walking.angles[2],
              "developer movement left a stale walking pose");
      require(actor.position == world.combat().unit(id).position,
              "developer movement left a stale combat position");
      if(tick >= 1 && tick <= 40) {
        require(world.timing.frozen, "developer freeze was lost");
      }
      if(tick == 2) {
        require(actor.position != previous_position, "Alt+Up did not move the HERC");
      }
      if(tick == 3 || tick == 5) {
        require(actor.position == previous_position && actor.heading == previous_heading,
                "next frozen tick overwrote the developer pose");
      }
      if(tick == 4) {
        require(actor.heading == wrap_word(previous_heading + 2000), "Ctrl+Left did not change yaw");
      }
      if(tick == 7) {
        vec3<int32_t> delta{};
        for(size_t i = 0; i < 3; ++i) {
          delta[i] = actor.position[i] - previous_position[i];
        }
        auto distance = fast_distance(delta);
        require(distance >= 900 && distance <= 1100, "Ctrl+Alt+2 did not select the smaller movement step");
      }
      if(tick == 9) {
        require(health.main != previous_health, "developer damage did not reach component health");
      }
      if(tick == 40) {
        require(health.active.size() == 29, "invalid-component test requires the 29-component HERC");
        auto const &rng = scene.random.snapshot();
        require(health.main == previous_health && rng.words == previous_random.words &&
                    rng.first == previous_random.first && rng.second == previous_random.second,
                "invalid developer damage changed health or consumed RNG");
      }
      if(tick == 41) {
        require(world.timing.step && !world.timing.frozen, "single-step was not armed");
      }
      if(tick == 42) {
        require(!world.timing.step && world.timing.frozen, "single-step did not freeze again");
      }
      if(tick == 43) {
        require(!world.timing.frozen, "Alt+S did not resume");
      }
      previous_position = actor.position;
      previous_heading = actor.heading;
      previous_health = health.main;
      previous_random = scene.random.snapshot();
    };
    window display{1};
    auto result = play_mission(display, resources, script, squad.members, flags, commands.size(), {},
                               nullptr, default_options(), {}, {}, mode == 2, 0, nullptr, &probe);
    require(observed == commands.size() + 1 && !result.ended, "incomplete developer window test");
  }
  std::cout << "live developer bindings, freeze/step, pose synchronization, damage and disabled gates pass\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

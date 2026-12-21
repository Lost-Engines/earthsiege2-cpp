#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/demo_playback.h"
#include "simulation/mission_clock.h"
#include "simulation/joystick_input.h"
using earthsiege2::binary_reader;
using earthsiege2::default_options;
using earthsiege2::demo_mouse_scope;
using earthsiege2::demo_playback;
using earthsiege2::prepare_demo;
using earthsiege2::read_file;
using earthsiege2::read_replay;
using earthsiege2::recorded_mouse;
using earthsiege2::replay_frame;
using earthsiege2::replay_tape;
using earthsiege2::resource_store;
void require(bool ok, char const *why) {
  if(!ok) {
    throw std::runtime_error{why};
  }
}
int main(int argc, char **argv) {
  try {
    require(argc == 2, "expected game directory");
    resource_store resources{argv[1]};
    size_t records{0};
    for(int i{1}; i <= 3; ++i) {
      auto path = resources.loose_file("TAPES/DEMO" + std::to_string(i) + ".TAP");
      auto tape = read_replay(read_file(path));
      auto live = default_options();
      live[0] = 0;
      live[1] = 0;
      live[2] = 1;
      live[3] = 2;
      live[8] = 0;
      live[9] = 3;
      live[10] = 1;
      auto start = prepare_demo(tape, live);
      require(start.script.header[0] == std::array{1, 2, 4}[i - 1], "recorded theater");
      require(start.squad.members.size() == (i == 2 ? 4u : 1u), "recorded squad");
      for(size_t n{0}; n < live.size(); ++n) {
        bool inherited = n < 4 || (n >= 8 && n <= 10);
        require(start.options[n] == (inherited ? live[n] : tape.files[3][n]), "exact seven live preferences");
      }
      binary_reader flags{tape.files[2]};
      for(auto f : start.flags) {
        require(f == flags.integer<int16_t>(), "recorded campaign flags");
      }
      // Recorded retail gameplay boundaries. DEMO2 uses the checked
      // component lookup. The remaining inputs belong to closing panels.
      auto const ticks = std::array<size_t, 3>{921, 857, 3350}[i - 1];
      auto const duration = std::array<uint64_t, 3>{117647, 127963, 384218}[i - 1];
      earthsiege2::demo_clock clock;
      uint64_t now = 1000;
      for(size_t n = 0; n < ticks; ++n) {
        if(n) {
          now += 7; // Drawing time consumes part of the next interval.
        }
        now += clock.wait_ms(now, tape.frames.at(n).delta);
      }
      require(now == 1000 + duration, "paced world updates use cumulative TAP time");
      require(clock.wait_ms(now + 1000, 256) == 0 && clock.wait_ms(now + 1000, 256) == 125,
              "a long stall resets the deadline without skipping an input");
      demo_playback player{tape};
      size_t command_count{0};
      size_t mouse_count{0};
      player.command = [&](uint16_t){++command_count;};
      player.mouse = [&](recorded_mouse const &){++mouse_count;};
      size_t wanted_commands{0};
      size_t wanted_mouse{0};
      for(auto const &frame : tape.frames) {
        auto device = player.poll(false, {});
        require(device.axes == frame.axes && device.delta == frame.delta, "recorded controls and clock");
        require(device.command == (frame.command & 0x47ff), "masked primary command");
        wanted_commands += frame.commands.size();
        wanted_mouse += frame.mouse.size();
        ++records;
      }
      require(command_count == wanted_commands && mouse_count == wanted_mouse, "all queued events delivered");
      player.poll(false, {});
      require(player.stopped(), "EOF leaves demo");
    }
    // A nested panel advances the same cursor without changing the caller's device
    // snapshot. Its receiver is restored on return, including during stack unwinding.
    replay_tape tape;
    replay_frame a;
    a.axes = {12, 34, 56, 78};
    a.delta = 221;
    a.command = 16;
    a.commands = {0x80d};
    a.mouse = {{20, 30, 1, 100}};
    tape.frames.push_back(a);
    a.command = 0;
    a.mouse = {{20, 30, 0, 101}};
    tape.frames.push_back(a);
    a.axes[0] = 99;
    a.mouse = {{21, 31, 1, 110}, {21, 31, 0, 111}};
    tape.frames.push_back(a);
    a.mouse = {{22, 32, 1, 150}, {22, 32, 0, 151}};
    tape.frames.push_back(a);
    demo_playback player{tape};
    int outer{0};
    int inner{0};
    bool twice{false};
    player.mouse = [&](recorded_mouse const &){++outer;};
    auto saved = player.poll(false, {});
    {
      demo_mouse_scope modal{&player, [&](recorded_mouse const &m){
        ++inner;
        if(m.up) {
          twice = m.twice;
        }
      }};
      player.poll(false, {});
      auto latched = player.poll(true, {true, true});
      require(latched.axes[0] == 0 && latched.axes[1] == 0, "original persistent playback latch");
    }
    player.poll(false, {});
    require(saved.command == 16 && saved.axes[0] == 12 && saved.delta == 221, "modal saved input block");
    require(outer == 3 && inner == 3 && twice, "modal receiver, release timing and shared cursor");
    earthsiege2::joystick_input input;
    input.enter_modal();
    demo_playback steering{tape};
    auto camera = steering.poll(false, input.steering_latch(true, false));
    auto missile = steering.poll(true, input.steering_latch(false, true));
    auto pilot = steering.poll(false, input.steering_latch(false, false));
    require(camera.axes[0] == 12 && camera.axes[1] == 34, "camera steering after Continue");
    require(missile.axes[0] == -12 && missile.axes[1] == 34, "missile steering and reverse control");
    require(!pilot.axes[0] && !pilot.axes[1] && pilot.axes[2] == 56, "retain the pilot latch");
    player.cancel();
    require(player.stopped(), "live key cancels attract demo");
    std::cout << records
              << " recorded input packets; bundle inheritance, queues and nested modal playback pass\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

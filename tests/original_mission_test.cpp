#include <cstdlib>
#include <iostream>
#include "render/scene_renderer.h"
#include "simulation/mission_clock.h"
#include "support/mission_controls.h"
#include "support/mission_snapshot.h"
namespace fixture = earthsiege2::fixture;
using earthsiege2::binary_reader;
using earthsiege2::mission_runtime;
using earthsiege2::pilot_controls;
using earthsiege2::read_file;
using earthsiege2::read_mission_script;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::scene_loader;
using earthsiege2::scene_renderer;
using earthsiege2::write_results;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"expected resources and original process fixture"};
  }
  resource_store resources{argv[1]};
  auto raw = read_file(argv[2]);
  binary_reader f{raw, "original mission"};
  auto magic = f.take(8);
  std::string_view format{reinterpret_cast<char const *>(magic.data()), magic.size()};
  if(format != "ES2RUN02" && format != "ES2RUN03") {
    f.fail("magic");
  }
  auto text{[&]{
    auto v = f.take(f.integer<uint16_t>());
    return std::string(v.begin(), v.end());
  }};
  auto blob{[&]{return f.take(f.integer<uint32_t>());}};
  auto cases = f.integer<uint16_t>();
  size_t snapshots{0};
  size_t fields{0};
  size_t values{0};
  for(unsigned ci{0}; ci < cases; ++ci) {
    auto name = text();
    auto script = read_mission_script(blob());
    auto squad = read_squad(blob());
    binary_reader flags_in{blob()};
    std::array<int16_t, 1000> flags;
    for(auto &v : flags) {
      v = flags_in.integer<int16_t>();
    }
    flags_in.require_end();
    auto count = f.integer<uint32_t>();
    binary_reader controls{blob()};
    if(count == 0) {
      f.fail("missing initial snapshot");
    }
    // V2 recorded fixed-step captures. V3 stores the elapsed milliseconds
    // supplied to the Windows clock before each simulation pass.
    binary_reader intervals{f.take(format == "ES2RUN03" ? size_t(count - 1) * 2 : 0)};
    earthsiege2::mission_clock clock{0};
    uint64_t now{0};
    bool expected_end = f.integer<uint8_t>();
    auto expected_results = blob();
    std::vector<std::string> keys(f.integer<uint16_t>());
    for(auto &k : keys) {
      k = text();
    }
    scene_loader loader{resources};
    auto scene = loader.load(script, squad.members);
    scene_renderer renderer{resources, scene};
    auto rigs = renderer.rigs(scene);
    mission_runtime world{resources, script, scene, rigs, squad.members, flags, [&](size_t id){
      return renderer.replace_model(scene, id);
    }};
    if(expected_end) {
      world.show_alert = fixture::accept_mission_ending;
    }
    bool finished{false};
    int command{0};
    world.primary_command = [&](pilot_controls &input){
      return fixture::mission_command(world, command, input);
    };
    fixture::mission_snapshot expected;
    for(uint32_t tick{0}; tick < count; ++tick) {
      if(tick) {
        pilot_controls input;
        input.turn = controls.integer<int16_t>();
        input.throttle = controls.integer<int16_t>();
        input.twist = controls.integer<int16_t>();
        input.pitch = controls.integer<int16_t>();
        input.fire = controls.integer<uint8_t>();
        controls.integer<uint8_t>();
        command = controls.integer<int16_t>();
        // Captures inject a built device packet, after native button-latch filtering.
        world.ordnance().trigger_latched = false;
        now += format == "ES2RUN03" ? intervals.integer<uint16_t>() : 40;
        auto delta = clock.advance(now);
        if(!delta) {
          f.fail("interval too short to advance the original simulation");
        }
        finished = world.step(input, delta);
        if(finished && (tick + 1 != count || !expected_end)) {
          f.fail(name + " ended before final captured tick");
        }
      }
      auto changed = f.integer<uint16_t>();
      for(unsigned j{0}; j < changed; ++j) {
        auto const &key{keys.at(f.integer<uint16_t>())};
        auto size = f.integer<uint16_t>();
        if(size == 65535) {
          expected.erase(key);
          continue;
        }
        auto &v{expected[key]};
        v.resize(size);
        for(auto &x : v) {
          x = f.integer<int32_t>();
        }
      }
      auto actual = fixture::capture_mission(scene, world);
      actual["alert"] = {world.final_status};
      actual["finished"] = {int(finished)};
      for(auto const &[key, wanted] : expected) {
        auto it = actual.find(key);
        auto where = name + " tick " + std::to_string(tick) + " " + key;
        if(it == actual.end()) {
          f.fail(where + " is missing");
        }
        if(it->second.size() != wanted.size()) {
          f.fail(where + " has wrong length");
        }
        for(size_t j{0}; j < wanted.size(); ++j) {
          if(it->second[j] != wanted[j]) {
            f.fail(where + "[" + std::to_string(j) + "] got " + std::to_string(it->second[j]) + " expected " +
                   std::to_string(wanted[j]));
          }
        }
        values += wanted.size();
        ++fields;
      }
      ++snapshots;
      fixture::prepare_mission_frame(world);
      world.take_events();
    }
    controls.require_end();
    if(finished != expected_end) {
      f.fail(name + " mission ending differs");
    }
    if(expected_end && !std::ranges::equal(write_results(world.results()), expected_results)) {
      f.fail(name + " RESULTS.DAT differs");
    }
  }
  f.require_end();
  std::cout << cases << " original-process runs, " << snapshots << " complete tick snapshots, " << fields
            << " named fields and " << values << " values match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

// The live demo path with snapshots at the original Sim_MainTick boundaries.
#include <cstdlib>
#include <fstream>
#include <iostream>
#include "platform/mission_window.h"
#include "simulation/demo_playback.h"
#include "simulation/view_camera.h"
#include "support/mission_snapshot.h"
namespace fixture = earthsiege2::fixture;
using earthsiege2::binary_reader;
using earthsiege2::crc32;
using earthsiege2::demo_playback;
using earthsiege2::device_input;
using earthsiege2::game_options;
using earthsiege2::load_options;
using earthsiege2::mission_probe;
using earthsiege2::mission_runtime;
using earthsiege2::mission_scene;
using earthsiege2::play_mission;
using earthsiege2::prepare_demo;
using earthsiege2::read_file;
using earthsiege2::read_replay;
using earthsiege2::replay_tape;
using earthsiege2::resource_store;
using earthsiege2::window;
namespace {
using observer = std::function<void(fixture::mission_snapshot const &)>;
void run(resource_store const &resources, replay_tape const &tape,
         game_options const &options, unsigned ticks,
         std::filesystem::path const &prefs, observer const &observe, bool lunar = false) {
  auto start = prepare_demo(tape, options);
  demo_playback demo{tape};
  mission_probe probe;
  probe.tick = [&](mission_scene const &scene, mission_runtime &world,
                   device_input const &input, bool ended, int alert){
    auto fields = fixture::capture_mission(scene, world);
    fields["alert"] = {alert};
    fields["finished"] = {int(ended)};
    fields["records"] = {int(demo.position())};
    auto bytes = input.snapshot();
    fields["input"] = std::vector<int32_t>(bytes.begin(), bytes.begin() + 34);
    fields["input"].insert(fields["input"].end(), bytes.begin() + 46,
                           bytes.end());
    observe(fields);
  };
  bool message_seen = false;
  if(lunar) {
    // DEMO3 toggles the pod with key 7 at record 179. The ticker scrolls
    // in from the right. Count the red glyphs inside the border only.
    probe.frame = [&](uint64_t tick, auto const &frame, auto const &palette){
      if(tick < 185 || tick > 205) return;
      int ink = 0;
      for(int y = 201; y < 218; ++y) {
        for(int x = 206; x < 435; ++x) {
          auto colour = palette.colours[frame.pixels()[y * frame.width() + x]];
          if((colour & 0xffffff) == 0xc00000) ++ink;
        }
      }
      if(ink > 80) message_seen = true;
    };
  }
  window display{1};
  play_mission(display, resources, start.script, start.squad.members,
               start.flags, ticks, {}, nullptr, start.options, prefs, {}, false,
               0, &demo, &probe);
  if(lunar && !message_seen) throw std::runtime_error{"missing DEMO3 jamming notice"};
}
void verify(resource_store const &resources,
            std::filesystem::path const &path) {
  auto data = read_file(path);
  binary_reader file{data, "original demo playback"};
  auto magic = file.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()),
                       magic.size()} != "ES2DEM02") {
    file.fail("magic");
  }
  auto string{[&]{
    auto b = file.take(file.integer<uint16_t>());
    return std::string{b.begin(), b.end()};
  }};
  auto blob{[&]{return file.take(file.integer<uint32_t>());}};
  auto count = file.integer<uint16_t>();
  size_t snapshots{0};
  size_t values{0};
  size_t departures{0};
  for(unsigned ci{0}; ci < count; ++ci) {
    auto name = string();
    auto tape_name = string();
    auto tape_data = read_file(resources.loose_file(tape_name));
    if(crc32(tape_data) != file.integer<uint32_t>()) {
      file.fail(name + " tape differs");
    }
    if(crc32(read_file(resources.loose_file("data/keyjoy.cfg"))) !=
        file.integer<uint32_t>()) {
      file.fail(name + " live keyjoy differs");
    }
    auto prefs = blob();
    game_options options{};
    if(prefs.size() != options.size()) {
      file.fail(name + " preference length");
    }
    std::ranges::copy(prefs, options.begin());
    auto rows = file.integer<uint32_t>();
    auto key_count = file.integer<uint16_t>();
    std::vector<std::string> keys;
    for(unsigned i{0}; i < key_count; ++i) {
      keys.push_back(string());
    }
    std::map<std::pair<uint32_t, std::string>, std::vector<int32_t>> permitted;
    auto departure_count = file.integer<uint16_t>();
    for(unsigned i{0}; i < departure_count; ++i) {
      auto tick = file.integer<uint32_t>();
      auto key = file.integer<uint16_t>();
      auto length = file.integer<uint16_t>();
      if(key >= keys.size()) {
        file.fail(name + " departure field index");
      }
      auto &value{permitted[{tick, keys[key]}]};
      for(unsigned j{0}; j < length; ++j) {
        value.push_back(file.integer<int32_t>());
      }
    }
    fixture::mission_snapshot expected;
    uint32_t checked{0};
    run(resources, read_replay(tape_data), options, rows - 1, {},
        [&](auto const &actual){
          if(checked >= rows) {
            file.fail(name + " extra snapshot");
          }
          auto changes = file.integer<uint16_t>();
          for(unsigned i{0}; i < changes; ++i) {
            auto key = file.integer<uint16_t>(),
                 length = file.integer<uint16_t>();
            if(key >= keys.size()) {
              file.fail(name + " field index");
            }
            if(length == 65535) {
              expected.erase(keys[key]);
              continue;
            }
            auto &v{expected[keys[key]]};
            v.clear();
            for(unsigned j{0}; j < length; ++j) {
              v.push_back(file.integer<int32_t>());
            }
          }
          for(auto const &[key, value] : expected) {
            auto found = actual.find(key);
            auto departure = permitted.find({checked, key});
            if(found == actual.end()) {
              file.fail(name + " missing " + key);
            }
            if(departure != permitted.end()) {
              if(found->second == value || found->second != departure->second) {
                file.fail(name + " invalid documented departure " + key);
              }
              permitted.erase(departure);
              ++departures;
            } else if(found->second != value) {
              file.fail(name + " tick " + std::to_string(checked) + " " + key);
            }
            values += value.size();
          }
          ++checked;
          ++snapshots;
        }, tape_name == "tapes/demo3.tap");
    if(checked != rows) {
      file.fail(name + " missing snapshots");
    }
    if(!permitted.empty()) {
      file.fail(name + " unused documented departures");
    }
  }
  file.require_end();
  std::cout << snapshots << " original demo snapshots and " << values
            << " values checked; " << departures
            << " documented departures from original undefined state\n";
}
void verify_williams(resource_store const &resources) {
  auto tape = read_replay(read_file(resources.loose_file("tapes/demo2.tap")));
  auto start = prepare_demo(tape, earthsiege2::default_options());
  demo_playback demo{tape};
  window display{1, earthsiege2::headless_mode()};
  mission_probe probe;
  probe.joystick = []{
    return std::vector<earthsiege2::host_joystick>{
        {0, std::vector<float>(4), std::vector<uint8_t>(8), std::vector<uint8_t>(1)}};
  };
  unsigned checked{0};
  auto check = [&](bool ok, char const *what){
    if(!ok) throw std::runtime_error{what};
    ++checked;
  };
  probe.tick = [&](mission_scene const &, mission_runtime &world, device_input const &input,
                   bool ended, int alert){
    auto tick = world.tick_count();
    if(tick == 1437) {
      // One focus read and 53 dialog polls between the two simulation ticks.
      check(alert == 9 && !ended && demo.position() == 1491, "DEMO2 Continue");
    } else if(tick > 1437 && tick < 1534) {
      check(input.axes == tape.frames.at(tick + 53).axes, "DEMO2 camera steering after Continue");
    }
  };
  // The Win95 trace samples the camera just before the following input poll.
  probe.camera = [&](uint64_t tick, earthsiege2::view_camera const &view){
    switch(tick) {
    case 1437: check(view.angles[0] == -3072 && view.distance == 6500, "DEMO2 Williams"); break;
    case 1445: check(view.angles[0] == 832, "DEMO2 camera pitch"); break;
    case 1475: check(view.distance == 17908 && view.speed == 512, "DEMO2 camera zoom"); break;
    case 1493: check(view.orbit[2] == 9920 && view.distance == 19300, "DEMO2 first camera turn"); break;
    case 1533:
      check(view.orbit[2] == -9856 && view.angles[2] == 27254 && view.position[0] == 300160 &&
                view.position[1] == 693724 && view.position[2] == 14921, "DEMO2 final camera position");
      break;
    }
  };
  auto result = play_mission(display, resources, start.script, start.squad.members, start.flags, 1534,
                             {}, nullptr, start.options, {}, {}, false, 0, &demo, &probe);
  if(checked != 102 || !result.ended || result.status != 9 || result.demo_records != 1901) {
    throw std::runtime_error{"DEMO2 ended outside the recorded sequence"};
  }
}
} // anonymous namespace
int main(int argc, char **argv) try {
  if(argc != 3 && argc != 6) {
    throw std::runtime_error{"expected resources and fixture, or resources, "
                             "tape, live preferences, ticks, output"};
  }
  resource_store resources{argv[1]};
  // The original captures have no live joystick. Keep the exclusion across
  // joystick subsystem restarts between the separate demo cases.
  if(argc == 3) {
    verify(resources, argv[2]);
    verify_williams(resources);
    return EXIT_SUCCESS;
  }
  auto tape = read_replay(read_file(argv[2]));
  std::ofstream output{argv[5]};
  if(!output) {
    throw std::runtime_error{"cannot create demo trace"};
  }
  run(resources, tape, load_options(argv[3]), std::stoul(argv[4]), argv[3],
      [&](auto const &fields){
        output << '{';
        bool first{true};
        for(auto const &[key, values] : fields) {
          if(!first) {
            output << ',';
          }
          first = false;
          output << '"' << key << "\":[";
          for(size_t i{0}; i < values.size(); ++i) {
            if(i) {
              output << ',';
            }
            output << values[i];
          }
          output << ']';
        }
        output << "}\n";
      });
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

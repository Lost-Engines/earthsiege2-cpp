#include <algorithm>
#include <cstdlib>
#include <format>
#include <iostream>
#include <map>
#include "platform/mission_window.h"
#include "media/audio_mixer.h"
#include "simulation/mission_combat.h"
#include "simulation/model_math.h"
using earthsiege2::audio_clip;
using earthsiege2::binary_reader;
using earthsiege2::bytes;
using earthsiege2::cockpit_panels;
using earthsiege2::combat_event;
using earthsiege2::combat_event_kind;
using earthsiege2::device_input;
using earthsiege2::framebuffer;
using earthsiege2::game_options;
using earthsiege2::mission_probe;
using earthsiege2::model_transform;
using earthsiege2::palette;
using earthsiege2::play_mission;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_mission_script;
using earthsiege2::read_mission_text;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::sample_output;
using earthsiege2::transform_point;
using earthsiege2::vec3;
using earthsiege2::window;
namespace {
auto transform(binary_reader &f)->model_transform {
  model_transform result;
  for(auto &v : result.basis) {
    v = f.integer<int16_t>();
  }
  result.type = f.integer<uint8_t>();
  result.flags = f.integer<uint8_t>();
  for(auto &v : result.translation) {
    v = f.integer<int32_t>();
  }
  return result;
}
auto point(binary_reader &f)->vec3<int32_t> {
  vec3<int32_t> result;
  for(auto &v : result) {
    v = f.integer<int32_t>();
  }
  return result;
}
// The fixture observes requests and presentation RNG, not PCM or voice duration.
// A live logical device is required: the original -s path skips variation RNG.
struct silent_output : sample_output {
  auto start(audio_clip, int, int, int, uint32_t)->uint64_t override {
    return 0;
  }
  void volume(uint64_t, int) override {}
  void pan(uint64_t, int) override {}
  void pitch(uint64_t, uint32_t) override {}
  void stop(uint64_t) override {}
  auto playing(uint64_t)->bool override {
    return false;
  }
};
struct sound {
  uint32_t tick;
  bool position;
  int id;
  vec3<int32_t> source;
  bool departure;
  model_transform original;
  model_transform world;
  vec3<int32_t> original_point;
  vec3<int32_t> world_point;
};
} // anonymous namespace
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"expected resources and native sound-camera fixture"};
  }
  resource_store resources{argv[1]};
  auto data = read_file(argv[2]);
  binary_reader f{data, "original sound camera"};
  auto magic = f.take(8);
  auto format = std::string_view{reinterpret_cast<char const *>(magic.data()), magic.size()};
  if(format != "ES2SVC01" && format != "ES2SVC02") {
    f.fail("magic");
  }
  auto blob{[&]{return f.take(f.integer<uint32_t>());}};
  auto script = read_mission_script(blob());
  auto squad = read_squad(blob());
  auto flag_bytes = blob();
  binary_reader flag_reader{flag_bytes};
  std::array<int16_t, 1000> flags;
  for(auto &v : flags) {
    v = flag_reader.integer<int16_t>();
  }
  flag_reader.require_end();
  auto text = read_mission_text(blob());
  auto prefs = blob();
  game_options options{};
  if(prefs.size() != options.size()) {
    f.fail("preferences");
  }
  std::ranges::copy(prefs, options.begin());
  auto ticks = f.integer<uint32_t>();
  auto inputs = blob();
  auto count = f.integer<uint32_t>();
  std::vector<sound> expected;
  for(uint32_t i{0}; i < count; ++i) {
    sound row;
    row.tick = f.integer<uint32_t>();
    row.position = f.integer<uint8_t>();
    row.id = f.integer<int32_t>();
    row.source = point(f);
    row.departure = f.integer<uint8_t>();
    row.original = transform(f);
    row.world = transform(f);
    row.original_point = point(f);
    row.world_point = point(f);
    // Both recorded original views are retained. No original expectation is
    // replaced to conceal the heads-down map's stale-camera defect.
    if(transform_point(row.source, row.original) != row.original_point ||
       transform_point(row.source, row.world) != row.world_point) {
      f.fail("native view-point transform");
    }
    if(!row.departure && row.original_point != row.world_point) {
      f.fail("unlabelled departure");
    }
    expected.push_back(row);
  }
  struct frame {
    bytes pixels;
    bytes palette;
    std::array<uint16_t, 56> random_words;
    uint8_t first{0};
    uint8_t second{0};
    bool pixels_checked{false};
    bool random_checked{false};
  };
  std::map<uint64_t, frame> frames;
  if(format == "ES2SVC02") {
    auto count = f.integer<uint32_t>();
    for(uint32_t i{0}; i < count; ++i) {
      auto tick = f.integer<uint32_t>();
      frame row;
      row.pixels = blob();
      row.palette = blob();
      for(auto &word : row.random_words) {
        word = f.integer<uint16_t>();
      }
      row.first = f.integer<uint8_t>();
      row.second = f.integer<uint8_t>();
      if(!frames.emplace(tick, row).second) {
        f.fail("duplicate frame tick");
      }
    }
  }
  f.require_end();
  size_t checked{0};
  size_t departures{0};
  binary_reader controls{inputs};
  silent_output output;
  mission_probe probe;
  probe.audio = &output;
  probe.input = [&](uint64_t){
    device_input d;
    d.delta = 81;
    for(auto &v : d.axes) {
      v = controls.integer<int16_t>();
    }
    d.trigger = controls.integer<uint8_t>();
    controls.integer<uint8_t>();
    d.command = controls.integer<int16_t>();
    return d;
  };
  probe.sound = [&](uint64_t tick, combat_event const &e, model_transform const &listener){
    if(e.kind != combat_event_kind::sound && e.kind != combat_event_kind::sound_position) {
      return;
    }
    if(checked == expected.size()) {
      f.fail("extra sound event");
    }
    auto const &row{expected[checked++]};
    if(tick != row.tick || (e.kind == combat_event_kind::sound_position) != row.position ||
       e.value != row.id || e.position != row.source) {
      f.fail(std::format("sound event {} at tick {}: expected tick {} / id {} / ({},{},{}), got actor {} / id {} / ({},{},{})",
                         checked, tick, row.tick, row.id, row.source[0], row.source[1], row.source[2],
                         e.actor, e.value, e.position[0], e.position[1], e.position[2]));
    }
    if(listener.basis != row.world.basis || listener.translation != row.world.translation ||
       listener.type != row.world.type) {
      f.fail(std::format("tick {} sound {}: world listener transform differs", tick, e.value));
    }
    auto p = transform_point(e.position, listener);
    if(p != row.world_point) {
      f.fail(std::format("tick {} sound {} listener: expected {},{},{} got {},{},{}",
                         tick, e.value, row.world_point[0], row.world_point[1], row.world_point[2], p[0], p[1], p[2]));
    }
    departures += row.departure;
  };
  probe.frame = [&](uint64_t tick, framebuffer const &image, palette const &colours){
    auto it = frames.find(tick);
    if(it == frames.end()) {
      return;
    }
    auto &row{it->second};
    if(!std::ranges::equal(image.pixels(), row.pixels)) {
      f.fail(std::format("tick {}: complete battle frame differs", tick));
    }
    std::vector<uint8_t> rgb;
    for(auto colour : colours.dac_colours) {
      rgb.insert(rgb.end(), colour.begin(), colour.end());
    }
    if(!std::ranges::equal(rgb, row.palette)) {
      f.fail(std::format("tick {}: battle palette differs", tick));
    }
    row.pixels_checked = true;
  };
  probe.presentation = [&](uint64_t tick, random_state const &rng, cockpit_panels const &){
    auto it = frames.find(tick);
    if(it == frames.end()) {
      return;
    }
    auto &row{it->second};
    auto const &state{rng.snapshot()};
    if(state.words != row.random_words || state.first != row.first || state.second != row.second) {
      f.fail(std::format("tick {}: presentation RNG differs", tick));
    }
    row.random_checked = true;
  };
  window display{1};
  play_mission(display, resources, script, squad.members, flags, ticks, {}, nullptr,
               options, {}, text, false, 0, nullptr, &probe);
  controls.require_end();
  if(checked != expected.size()) {
    f.fail("missing original sound event");
  }
  for(auto const &[tick, row] : frames) {
    if(!row.pixels_checked || !row.random_checked) {
      f.fail(std::format("tick {}: missing frame or presentation RNG", tick));
    }
  }
  std::cout << checked << " original sound events and world-view placements; " << departures
            << " documented map-camera repairs; " << frames.size() << " full frames and RNG states\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

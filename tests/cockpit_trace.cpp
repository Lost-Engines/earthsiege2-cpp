// Capture or check the live compositor at original-process frame boundaries.
#include <algorithm>
#include <cstdlib>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include "platform/mission_window.h"
#include "render/panel_lifecycle.h"
using earthsiege2::binary_reader;
using earthsiege2::bytes;
using earthsiege2::cockpit_panels;
using earthsiege2::device_input;
using earthsiege2::framebuffer;
using earthsiege2::game_options;
using earthsiege2::load_options;
using earthsiege2::mission_probe;
using earthsiege2::mission_script;
using earthsiege2::mission_window_result;
using earthsiege2::palette;
using earthsiege2::play_mission;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_mission_script;
using earthsiege2::read_mission_text;
using earthsiege2::read_squad;
using earthsiege2::resource_store;
using earthsiege2::squad_data;
using earthsiege2::window;

namespace {
auto flags_from(bytes data) {
  binary_reader reader{data};
  std::array<int16_t, 1000> flags;
  for(auto &value : flags) {
    value = reader.integer<int16_t>();
  }
  reader.require_end();
  return flags;
}

auto run(resource_store const &resources, mission_script const &script,
         squad_data const &squad, std::span<int16_t const, 1000> flags,
         game_options options, std::span<std::string const> text,
         unsigned ticks, bytes controls, decltype(mission_probe::frame) frame,
         decltype(mission_probe::presentation) presentation = {})
->mission_window_result {
  binary_reader input{controls};
  mission_probe probe;
  probe.input = [&](uint64_t){
    device_input d;
    d.delta = 81;
    if(!controls.empty()) {
      for(auto &v : d.axes) {
        v = input.integer<int16_t>();
      }
      d.trigger = input.integer<uint8_t>();
      input.integer<uint8_t>();
      d.command = input.integer<int16_t>();
    }
    return d;
  };
  probe.frame = std::move(frame);
  probe.presentation = std::move(presentation);
  window display{1};
  return play_mission(display, resources, script, squad.members, flags, ticks,
                      {}, nullptr, options, {}, text, false, 0, nullptr,
                      &probe);
}

auto palette_bytes(palette const &colours) {
  std::vector<uint8_t> result;
  for(auto rgb : colours.dac_colours) {
    result.insert(result.end(), rgb.begin(), rgb.end());
  }
  return result;
}

// Keep the 114-byte Windows snapshots separate from the large image fixtures.
// Every image has a corresponding presentation state, keyed by case and tick.
using random_frames = std::map<uint32_t, random_state::state>;
auto read_random_frames(std::filesystem::path const &path) {
  auto data = read_file(path);
  binary_reader file{data, "cockpit random states"};
  auto magic = file.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), magic.size()} != "ES2RNG01") {
    file.fail("magic");
  }
  std::map<std::string, random_frames> cases;
  auto count = file.integer<uint16_t>();
  for(unsigned i{0}; i < count; ++i) {
    auto name = file.take(file.integer<uint16_t>());
    auto [entry, added] = cases.try_emplace(std::string{name.begin(), name.end()});
    if(!added) {
      file.fail("duplicate capture");
    }
    auto frames = file.integer<uint16_t>();
    for(unsigned j{0}; j < frames; ++j) {
      auto tick = file.integer<uint32_t>();
      random_state::state state;
      for(auto &word : state.words) {
        word = file.integer<uint16_t>();
      }
      state.first = file.integer<uint8_t>();
      state.second = file.integer<uint8_t>();
      if(!entry->second.emplace(tick, state).second) {
        file.fail("duplicate tick");
      }
    }
  }
  file.require_end();
  return cases;
}

void verify(resource_store const &resources,
            std::filesystem::path const &path) {
  auto random = read_random_frames(path.parent_path() / "cockpit-random.bin");
  auto data = read_file(path);
  binary_reader file{data, "original cockpit frames"};
  auto magic = file.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()),
                       magic.size()} != "ES2FRM01") {
    file.fail("magic");
  }
  auto blob{[&]{return file.take(file.integer<uint32_t>());}};
  auto cases = file.integer<uint16_t>();
  size_t checked{0};
  for(unsigned ci{0}; ci < cases; ++ci) {
    auto name_bytes = file.take(file.integer<uint16_t>());
    std::string name{name_bytes.begin(), name_bytes.end()};
    auto script = read_mission_script(blob());
    auto squad = read_squad(blob());
    auto flags = flags_from(blob());
    auto text = read_mission_text(blob());
    auto prefs = blob();
    game_options options{};
    if(prefs.size() != options.size()) {
      file.fail("preferences length");
    }
    std::ranges::copy(prefs, options.begin());
    auto ticks = file.integer<uint32_t>();
    auto controls = blob();
    if(controls.size() != size_t(ticks) * 12) {
      file.fail("control stream length");
    }
    struct expected_frame {
      bytes indices;
      bytes palette;
    };
    std::map<uint64_t, expected_frame> frames;
    auto &states = random.at(name);
    auto count = file.integer<uint16_t>();
    for(unsigned i{0}; i < count; ++i) {
      auto tick = file.integer<uint32_t>();
      if(!states.contains(tick) || !frames.emplace(tick, expected_frame{blob(), blob()}).second) {
        file.fail(name + ": unpaired frame");
      }
    }
    run(resources, script, squad, flags, options, text, ticks, controls,
        [&](uint64_t tick, framebuffer const &frame, palette const &colours){
          auto found = frames.find(tick);
          if(found == frames.end()) {
            return;
          }
          auto const &expected{found->second};
          auto actual = frame.pixels();
          if(actual.size() != expected.indices.size()) {
            file.fail("frame dimensions");
          }
          size_t differences{0};
          for(size_t i{0}; i < actual.size(); ++i) {
            differences += actual[i] != expected.indices[i];
          }
          if(differences) {
            file.fail(std::format("{} tick {}: {} differing pixels", name, tick,
                                  differences));
          }
          if(!std::ranges::equal(palette_bytes(colours), expected.palette)) {
            file.fail(std::format("{} tick {}: palette differs", name, tick));
          }
          ++checked;
          frames.erase(found);
        },
        [&](uint64_t tick, random_state const &rng, cockpit_panels const &){
          auto found = states.find(uint32_t(tick));
          if(found == states.end()) {
            return;
          }
          auto const &expected = found->second;
          auto const &state = rng.snapshot();
          if(state.words != expected.words || state.first != expected.first || state.second != expected.second) {
            file.fail(std::format("{} tick {}: presentation RNG differs", name, tick));
          }
          states.erase(found);
        });
    if(!frames.empty() || !states.empty()) {
      file.fail(name + ": missing captured frame");
    }
  }
  file.require_end();
  std::cout << checked
            << " complete original cockpit frames, palettes and presentation RNG states match exactly\n";
}
} // namespace

int main(int argc, char **argv) try {
  if(argc != 3 && argc < 6) {
    throw std::runtime_error{
        "expected resources and fixture, or resources, handoff, preferences, "
        "output directory, ticks [inputs [capture-tick...]]"};
  }
  resource_store resources{argv[1]};
  if(argc == 3) {
    verify(resources, argv[2]);
    return EXIT_SUCCESS;
  }
  std::filesystem::path handoff{argv[2]};
  std::filesystem::path output{argv[4]};
  auto script = read_mission_script(read_file(handoff / "script.dat"));
  auto squad = read_squad(read_file(handoff / "player.mec"));
  auto flags = flags_from(read_file(handoff / "mission.var"));
  auto text = read_mission_text(read_file(handoff / "mission.str"));
  auto controls = argc >= 7 ? read_file(argv[6]) : std::vector<uint8_t>{};
  std::set<uint64_t> selected_ticks;
  for(int i{7}; i < argc; ++i) {
    auto tick = std::stoull(argv[i]);
    if(!tick || tick > std::stoull(argv[5])) {
      throw std::runtime_error{"capture tick outside the requested run"};
    }
    selected_ticks.insert(tick);
  }
  std::filesystem::create_directories(output);
  auto result =
      run(resources, script, squad, flags, load_options(argv[3]), text,
          std::stoul(argv[5]), controls,
          [&](uint64_t tick, framebuffer const &frame, palette const &colours){
            if(!selected_ticks.empty() && !selected_ticks.contains(tick)) {
              return;
            }
            auto stem = output / std::format("frame-{:05}", tick);
            std::ofstream indices{stem.string() + ".idx", std::ios::binary};
            auto pixels = frame.pixels();
            indices.write(reinterpret_cast<char const *>(pixels.data()),
                          pixels.size());
            std::ofstream palette{stem.string() + ".pal", std::ios::binary};
            for(auto rgb : colours.dac_colours) {
              for(auto v : rgb) {
                palette.put(char(v));
              }
              palette.put(0);
            }
            if(!indices || !palette) {
              throw std::runtime_error{"cannot write frame capture"};
            }
          },
          [&](uint64_t tick, random_state const &random, cockpit_panels const &panels){
            if(!selected_ticks.empty() && !selected_ticks.contains(tick)) {
              return;
            }
            auto stem = output / std::format("frame-{:05}", tick);
            std::ofstream state{stem.string() + ".presentation"};
            auto const &rng{random.snapshot()};
            for(auto word : rng.words) {
              state << word << ' ';
            }
            state << rng.first << ' ' << rng.second << '\n';
            for(auto const &row : panels.diagnostics()) {
              for(auto value : row) {
                state << value << ' ';
              }
              state << '\n';
            }
          });
  std::cout << "Captured cockpit frames; status " << result.status << '\n';
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

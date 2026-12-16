#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "platform/audio_output.h"
#include "platform/mission_preview.h"
#include "platform/mission_window.h"
#include "platform/paths.h"
#include "platform/shell_runtime.h"
#include "platform/window.h"
#include "resources/resource_store.h"
#include "simulation/demo_playback.h"

namespace earthsiege2 {

auto number(std::string const &text)->unsigned int {
  unsigned int value{0};
  auto const [end, error]{std::from_chars(text.data(), text.data() + text.size(), value)};
  if(error != std::errc{} || end != text.data() + text.size()) {
    throw std::runtime_error{"invalid number: " + text};
  }
  return value;
}

auto run(int argc, char **argv)->int {
  auto const directory = executable_directory();
  auto const assets = !directory.empty() && std::filesystem::is_directory(directory / "assets")
                          ? directory / "assets" : std::filesystem::path{ES2_DEFAULT_ASSETS};
  auto data = assets / "game";
  std::filesystem::path screenshot;
  std::filesystem::path script_path;
  std::filesystem::path squad_path;
  std::filesystem::path demo_path;
  unsigned int scale{0};
  unsigned int frames{0};
  bool inspect{false};
  bool preview{false};
  bool paced{false};
  shell_run_options options;
  options.manual = assets / "manual/index.html";
  for(int i{1}; i < argc; ++i) {
    std::string const argument{argv[i]};
    auto next{[&]()->std::string {
      if(++i == argc) {
        throw std::runtime_error{"missing value after " + argument};
      }
      return argv[i];
    }};
    if(argument == "--data") {
      data = next();
    } else if(argument == "--scale") {
      scale = number(next());
    } else if(argument == "--frames") {
      frames = number(next());
    } else if(argument == "--screenshot") {
      screenshot = next();
    } else if(argument == "--demo") {
      demo_path = next();
    } else if(argument == "--paced") {
      paced = true;
    } else if(argument == "--script") {
      script_path = next();
    } else if(argument == "--squad") {
      squad_path = next();
    } else if(argument == "--preview") {
      preview = true;
    } else if(argument == "--inspect") {
      inspect = true;
    } else if(argument == "--save-dir") {
      options.saves = next();
    } else if(argument == "--skip-intro") {
      options.skip_intro = true;
    } else if(argument == "--no-movies") {
      options.no_movies = true;
    } else if(argument == "--developer" || argument == "-SPRUNKNOWN") {
      options.developer = !options.developer;
    } else if(argument == "--no-audio") {
      options.no_audio = true;
    } else if(argument == "--help") {
      std::cout
          << "Earthsiege 2 C++\n  --data DIRECTORY  Original installation or VOL directory\n  --scale N      "
             "   Integer window scale (default: fit desktop)\n  --frames N        Exit after N frames "
             "(automation)\n  --screenshot FILE Save the final canvas as a PPM\n  --script FILE     Inspect "
             "a compiled original mission (script.dat)\n  --squad FILE      Run with its player.mec squad\n  "
             "--demo N|FILE     Play built-in demo 1, 2 or 3, or a TAP file\n  "
             "--paced           Play --demo at recorded speed\n  "
             "--preview         Use the free-camera inspection view\n  "
             "--inspect         List the effective archive resources\n  --save-dir PATH   Override the "
             "per-user save directory\n  --skip-intro      Start at the main menu\n  --no-movies       Skip "
             "all AVI presentations\n  --developer       Enable original developer camera keys\n  --no-audio "
             "       Run without opening an audio device\n";
      return EXIT_SUCCESS;
    } else {
      throw std::runtime_error{"unknown option: " + argument};
    }
  }
  if(paced && demo_path.empty()) {
    throw std::runtime_error{"--paced requires --demo"};
  }
  resource_store resources{data};
  if(inspect) {
    for(auto const target : {program::shell, program::simulator}) {
      for(auto const &[name, reference] : resources.entries(target)) {
        std::cout << (target == program::shell ? "shell" : "simulator") << '\t' << name << '\t'
                  << reference.archive_name << '\t' << reference.entry->size << '\n';
      }
    }
    return EXIT_SUCCESS;
  }
  if(!demo_path.empty()) {
    if(!script_path.empty() || !squad_path.empty() || preview) {
      throw std::runtime_error{"--demo cannot be combined with --script, --squad or --preview"};
    }
    if(demo_path == "1" || demo_path == "2" || demo_path == "3") {
      auto name = "tapes/demo" + demo_path.string() + ".tap";
      demo_path = resources.loose_file(name);
      if(demo_path.empty()) {
        throw std::runtime_error{"missing recorded demo " + name + " in " + data.string()};
      }
    }
    auto tape = read_replay(read_file(demo_path));
    window display{scale};
    audio_output audio{!options.no_audio};
    if(options.saves.empty()) {
      options.saves = user_save_directory();
    }
    auto prefs = options.saves / "prefs.cfg";
    auto start = prepare_demo(tape, load_options(prefs));
    demo_playback demo{tape};
    demo.paced = paced;
    play_mission(display, resources, start.script, start.squad.members, start.flags, frames, screenshot,
                 &audio, start.options, prefs, {}, options.developer, 0, &demo);
    return EXIT_SUCCESS;
  }
  if(!script_path.empty()) {
    auto const script{read_mission_script(read_file(script_path))};
    auto const squad{squad_path.empty() ? squad_data{} : read_squad(read_file(squad_path))};
    if(preview || squad.members.empty()) {
      preview_mission(resources, script, squad.members, scale, frames, screenshot);
    } else {
      window display{scale};
      std::array<int16_t, 1000> flags{};
      audio_output audio{!options.no_audio};
      if(options.saves.empty()) {
        options.saves = user_save_directory();
      }
      auto prefs_file = options.saves / "prefs.cfg";
      auto text_path = script_path.parent_path() / "mission.str";
      auto mission_text = std::filesystem::exists(text_path) ? read_mission_text(read_file(text_path))
                                                             : std::vector<std::string>{};
      play_mission(display, resources, script, squad.members, flags, frames, screenshot, &audio,
                   load_options(prefs_file), prefs_file, mission_text, options.developer);
    }
    return EXIT_SUCCESS;
  }
  options.data = data;
  options.scale = scale;
  options.frames = frames;
  options.screenshot = screenshot;
  run_shell(resources, options);
  return EXIT_SUCCESS;
}

} // namespace earthsiege2

int main(int argc, char **argv) {
  try {
    return earthsiege2::run(argc, argv);
  } catch(std::exception const &error) {
    std::cerr << "Earthsiege 2: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

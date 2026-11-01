#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "platform/window.h"
#include "platform/mission_preview.h"
#include "resources/resource_store.h"

namespace earthsiege2 {

auto number(std::string const &text)->unsigned int {
  unsigned int value{};
  auto const [end, error]{std::from_chars(text.data(), text.data() + text.size(), value)};
  if(error != std::errc{} || end != text.data() + text.size()) throw std::runtime_error{"invalid number: " + text};
  return value;
}

auto run(int argc, char **argv)->int {
  std::filesystem::path data{ES2_DEFAULT_DATA}, screenshot, script_path, squad_path;
  unsigned int scale{}, frames{};
  bool inspect{};
  for(int i{1}; i < argc; ++i) {
    std::string const argument{argv[i]};
    auto next{[&]()->std::string {
      if(++i == argc) throw std::runtime_error{"missing value after " + argument};
      return argv[i];
    }};
    if(argument == "--data") data = next();
    else if(argument == "--scale") scale = number(next());
    else if(argument == "--frames") frames = number(next());
    else if(argument == "--screenshot") screenshot = next();
    else if(argument == "--script") script_path = next();
    else if(argument == "--squad") squad_path = next();
    else if(argument == "--inspect") inspect = true;
    else if(argument == "--help") {
      std::cout << "Earthsiege 2 C++\n  --data DIRECTORY  Original installation or VOL directory\n  --scale N         Integer window scale (default: fit desktop)\n  --frames N        Exit after N frames (automation)\n  --screenshot FILE Save the final canvas as a PPM\n  --script FILE     Inspect a compiled original mission (script.dat)\n  --squad FILE      Load its player.mec squad\n  --inspect         List the effective archive resources\n";
      return EXIT_SUCCESS;
    } else throw std::runtime_error{"unknown option: " + argument};
  }
  resource_store resources{data};
  if(inspect) {
    for(auto const target : {program::shell, program::simulator}) {
      for(auto const &[name, reference] : resources.entries(target)) {
        std::cout << (target == program::shell ? "shell" : "simulator") << '\t' << name << '\t' << reference.archive_name << '\t' << reference.entry->size << '\n';
      }
    }
    return EXIT_SUCCESS;
  }
  if(!script_path.empty()) {
    auto const script{read_mission_script(read_file(script_path))};
    auto const squad{squad_path.empty() ? squad_data{} : read_squad(read_file(squad_path))};
    preview_mission(resources, script, squad.members, scale, frames, screenshot);
    return EXIT_SUCCESS;
  }
  auto const colours{read_palette(resources.read("dpl/bay.dpl", program::shell))};
  std::vector<bitmap> scenes;
  for(auto const name : {"dbm/bay2a_84.dbm", "dbm/bay1.dbm", "dbm/bay2.dbm", "dbm/bay3.dbm", "dbm/bay4.dbm"}) {
    scenes.push_back(read_bitmaps(resources.read(name, program::shell)).at(0));
  }
  framebuffer frame;
  window display{scale};
  display.title("Earthsiege 2 C++ - resource preview: arrows change scene, Esc exits");
  size_t scene{};
  unsigned int rendered{};
  bool running{true};
  while(running) {
    SDL_Event event{};
    while(display.poll(event)) {
      if(event.type == SDL_QUIT) running = false;
      if(event.type == SDL_KEYDOWN) {
        if(event.key.keysym.sym == SDLK_ESCAPE) running = false;
        if(event.key.keysym.sym == SDLK_RIGHT) scene = (scene + 1) % scenes.size();
        if(event.key.keysym.sym == SDLK_LEFT) scene = (scene + scenes.size() - 1) % scenes.size();
      }
    }
    frame.image(scenes[scene], 0, 0);
    display.present(frame, colours);
    if(frames && ++rendered >= frames) running = false;
    SDL_Delay(10);
  }
  if(!screenshot.empty()) frame.save(screenshot, colours);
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

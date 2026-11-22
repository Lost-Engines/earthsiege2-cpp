#include <array>
#include <cstdlib>
#include <format>
#include <iostream>
#include <set>
#include "platform/audio_output.h"
#include "resources/resource_store.h"
#include "resources/strings.h"
using earthsiege2::attributed_string;
using earthsiege2::load_game_sample;
using earthsiege2::normalise_path;
using earthsiege2::program;
using earthsiege2::read_file;
using earthsiege2::read_string_groups;
using earthsiege2::resource_store;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"resources required"};
  }
  resource_store r{argv[1]};
  size_t speech{0};
  size_t samples{0};
  for(auto const &[name, source] : r.entries(program::simulator)) {
    if(name.starts_with("simvoice/") && name.ends_with(".wav")) {
      auto clip = load_game_sample(r.read(name));
      if(!clip || clip->empty() || clip->size() % 2) {
        throw std::runtime_error{"invalid voice " + name};
      }
      ++speech;
    }
  }
  size_t training{0};
  for(int mission{1}; mission <= 4; ++mission) {
    std::set<int> ids;
    for(auto const &group : read_string_groups(r.read(std::format("str/command{}.str", mission)))) {
      for(auto const &s : group) {
        ids.insert(s.attributes.at(0));
      }
    }
    for(int id : ids) {
      auto path = r.loose_file(std::format("SIMVOICE/TM{}_{:04}.WAV", mission, id + 1));
      if(path.empty()) {
        throw std::runtime_error{"missing training clip"};
      }
      auto clip = load_game_sample(read_file(path));
      if(!clip || clip->empty() || clip->size() % 2) {
        throw std::runtime_error{"invalid instructor recording"};
      }
      ++training;
    }
  }
  if(training != 65) {
    throw std::runtime_error{"incomplete instructor collection"};
  }
  std::vector<attributed_string> catalog;
  for(auto const &g : read_string_groups(r.read("str/sounds.str"))) {
    catalog.insert(catalog.end(), g.begin(), g.end());
  }
  for(int id : {24, 25, 26, 28}) {
    auto clip = load_game_sample(r.read("hmx/" + normalise_path(catalog[id].text)));
    if(clip->empty()) {
      throw std::runtime_error{"empty message tone"};
    }
    samples += clip->size();
  }
  std::array<uint8_t, 3> raw{0, 128, 255};
  auto clip = load_game_sample(raw);
  if(clip->size() != 24 || clip->at(0) != -32768 || clip->at(8) != 0 || clip->at(16) != 32512) {
    throw std::runtime_error{"raw sample levels/rate wrong"};
  }
  std::cout << speech << " archive speech clips and " << training << " instructor recordings decoded; "
            << samples << " stereo tone samples and raw levels checked\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

#include <cstdlib>
#include <iostream>
#include "render/preferences_panel.h"
using earthsiege2::binary_reader;
using earthsiege2::controls_panel_state;
using earthsiege2::default_options;
using earthsiege2::framebuffer;
using earthsiege2::game_options;
using earthsiege2::joystick_capabilities;
using earthsiege2::load_options;
using earthsiege2::preference_indices;
using earthsiege2::preference_panel_state;
using earthsiege2::preferences_art;
using earthsiege2::read_file;
using earthsiege2::read_palette;
using earthsiege2::resource_store;
using earthsiege2::save_selected_options;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"data and fixture required"};
  }
  resource_store resources{argv[1]};
  preferences_art art{resources};
  auto raw = read_file(argv[2]);
  binary_reader f{raw};
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2PREF1") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  int cases = word();
  int observations{0};
  for(int c{0}; c < cases; ++c) {
    bool control = word();
    bool razor = word();
    bool sound = word();
    bool voice = word();
    joystick_capabilities cap{bool(word()), word(), bool(word()), bool(word()), bool(word())};
    game_options options;
    for(auto &v : options) {
      v = word();
    }
    preference_panel_state prefs{options, sound, voice};
    controls_panel_state ctl{options, razor, cap};
    int steps = word();
    auto check{[&](int actual, std::string const &name, int step){
      int expected = word();
      if(actual != expected) {
        throw std::runtime_error{"case " + std::to_string(c) + " step " + std::to_string(step) + " " + name +
                                 ": " + std::to_string(actual) + " != " + std::to_string(expected)};
      }
    }};
    for(int k{0}; k < steps; ++k) {
      int row = word();
      bool right = word();
      if(control) {
        ctl.click(row, right);
      } else {
        prefs.click(row, right);
      }
      for(int i{0}; i < 54; ++i) {
        check(options[i], "option " + std::to_string(i), k);
      }
      check(control ? ctl.focus : prefs.focus, "focus", k);
      check(control ? ctl.selected : prefs.selected, "selected", k);
      for(int i{0}; i < (control ? 14 : 11); ++i) {
        check(control ? ctl.states[i] : prefs.states[i], "widget " + std::to_string(i), k);
      }
      ++observations;
    }
    auto saved = control ? ctl.saved_indices()
                         : std::vector<int>(preference_indices.begin(), preference_indices.end());
    check(int(saved.size()), "save count", steps);
    for(auto i : saved) {
      check(i, "saved option", steps);
    }
    framebuffer frame;
    frame.clear(23);
    if(control) {
      art.paint(frame, options, ctl);
    } else {
      art.paint(frame, options, prefs);
    }
    std::vector<uint8_t> expected;
    int runs = word();
    for(int i{0}; i < runs; ++i) {
      int length = word();
      auto value = f.integer<uint8_t>();
      expected.insert(expected.end(), length, value);
    }
    size_t differences{0};
    int first{-1};
    for(size_t i{0}; i < expected.size(); ++i) {
      if(expected[i] != frame.pixels()[i]) {
        if(first < 0) {
          first = int(i);
        }
        ++differences;
      }
    }
    if(differences) {
      auto p = read_palette(resources.read("dpl/world0.dpl"));
      frame.save("preferences-actual.ppm", p);
      framebuffer wanted;
      std::copy(expected.begin(), expected.end(), wanted.pixels().begin());
      wanted.save("preferences-expected.ppm", p);
      throw std::runtime_error{"case " + std::to_string(c) + " pixels differ " + std::to_string(differences) +
                               " first " + std::to_string(first % 640) + "," + std::to_string(first / 640)};
    }
  }
  f.require_end();
  auto file = std::filesystem::temp_directory_path() / "es2-preferences-test" / "prefs.cfg";
  auto prior = default_options();
  prior[47] = 123;
  prior[53] = 211;
  save_selected_options(file, prior, preference_indices);
  auto changed = default_options();
  changed[0] = 0;
  changed[8] = 0;
  save_selected_options(file, changed, preference_indices);
  auto loaded = load_options(file);
  if(loaded[0] || loaded[8] || loaded[47] != 123 || loaded[53] != 211) {
    throw std::runtime_error{"selected save overwrote unrelated options"};
  }
  std::filesystem::remove(file);
  std::filesystem::remove(file.parent_path());
  std::cout << observations << " original preference/control clicks and " << cases
            << " complete panel rasters match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

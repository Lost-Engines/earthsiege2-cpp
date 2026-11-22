#include <iostream>
#include "platform/input_codes.h"
#include "platform/mission_alert.h"
#include "platform/mission_preferences.h"
namespace earthsiege2 {
void require(bool ok, char const *why) {
  if(!ok) {
    throw std::runtime_error{why};
  }
}
int run_test(int argc, char **argv) try {
  require(argc == 2, "expected game directory");
  window display{1};
  resource_store resources{argv[1]};
  alert_art art{resources};
  auto colours = read_palette(resources.read("dpl/world0.dpl"));
  framebuffer background;
  bool closed = false;
  int outer_events = 0;
  replay_tape tape;
  replay_frame record;
  record.delta = 221;
  record.mouse = {{320, 240, 1, 100}};
  tape.frames.push_back(record);
  record.mouse = {{320, 240, 0, 101}};
  tape.frames.push_back(record);
  record.mouse = {{20, 30, 1, 150}};
  tape.frames.push_back(record);
  demo_playback demo{tape};
  demo.mouse = [&](recorded_mouse const &){ ++outer_events; };
  auto answer = show_mission_alert(
      display, art, background, colours, 0, closed, {}, [&]{ return demo.poll(false, {true, true}); }, {},
      &demo);
  require(answer == 0 && !closed && demo.position() == 2, "recorded dialog click");
  demo.poll(false, {});
  require(outer_events == 1, "restore cockpit mouse receiver");
  // Use actual retail modal packets and their original screen coordinates.
  auto retail = read_replay(read_file(resources.loose_file("tapes/demo1.tap")));
  retail.frames.erase(retail.frames.begin(), retail.frames.begin() + 1017);
  demo_playback closing{retail};
  answer = show_mission_alert(
      display, art, background, colours, 3, closed, {}, [&]{ return closing.poll(false, {true, true}); }, {},
      &closing);
  require(answer == 0 && !closed && closing.position() == retail.frames.size(), "retail demo closing click");
  // Preferences can nest controls, which shares the cursor and consumes its own
  // focus-adoption record. Neither dialog advances the world clock.
  replay_tape prefs;
  record = {};
  record.delta = 237;
  for(int i = 0; i < 9; ++i) {
    record.command = 15;
    prefs.frames.push_back(record);
  }
  record.command = 28;
  prefs.frames.push_back(record);
  record.command = 0;
  prefs.frames.push_back(record);
  record.command = 1;
  prefs.frames.push_back(record);
  prefs.frames.push_back(record);
  demo_playback settings{prefs};
  auto options = default_options();
  int applies = 0;
  show_mission_preferences(
      display, resources, options, {}, false, true, true,
      [&](framebuffer &f, palette &p){
        f.clear();
        p = colours;
      },
      [&]{ ++applies; }, closed, {}, [&]{ return settings.poll(false, {true, true}); }, [](int){},
      &settings);
  require(!closed && settings.position() == 13 && !settings.stopped() && applies > 0,
          "recorded nested controls dialog");
  replay_tape empty;
  demo_playback eof{empty};
  require(show_mission_alert(
              display, art, background, colours, 0, closed, {}, [&]{ return eof.poll(false, {}); }, {},
              &eof) == -1 &&
              !closed,
          "EOF returns to shell from dialog");
  demo_playback cancelled{tape};
  window_event key{};
  key.type = event_type::key_down;
  key.key = GLFW_KEY_SPACE;
  display.post_event(key);
  require(show_mission_alert(
              display, art, background, colours, 0, closed, {}, [&]{ return cancelled.poll(false, {}); }, {},
              &cancelled) == -1 &&
              cancelled.stopped() && !closed,
          "live key leaves demo without quitting shell");
  for(auto code : {0x026, 0x226, 0x426, 0x626}) {
    require(replay_key(code) == GLFW_KEY_L, "native modifier banks");
  }
  require(replay_key(0xa6) == GLFW_KEY_UNKNOWN && replay_key(0x57) == GLFW_KEY_F11 && replay_key(0x4c) == GLFW_KEY_KP_5,
          "native release and function/keypad codes");
  std::cout << "Recorded clicks, retail closing panel, nested preferences, EOF and live abort pass\n";
  return 0;
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return 1;
}

} // namespace earthsiege2

int main(int argc, char **argv) {
  return earthsiege2::run_test(argc, argv);
}

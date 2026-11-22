#include <iostream>
#include <stdexcept>
#include "platform/joystick.h"
#include "platform/mission_preferences.h"
namespace earthsiege2 {
int run_test(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"resources and save directory required"};
  }
  host_joystick hardware{
    .id = 0,
    .axes = {0, 0, 0, 0},
    .buttons = std::vector<uint8_t>(8),
    .hats = {0}
  };
  joystick_device joystick{[&]{return std::vector{hardware};}};
  auto cap = joystick.capabilities();
  if(!cap.present || cap.buttons != 8) {
    throw std::runtime_error{"virtual capability block"};
  }
  window display{1};
  resource_store resources{argv[1]};
  auto options = default_options();
  initialise_joystick_options(options, true);
  auto file = std::filesystem::path{argv[2]} / "prefs.cfg";
  joystick_input input;
  input.enter_modal();
  int polls{0};
  int applies{0};
  bool closed{false};
  auto key{[&](int code){
    display.post_event({
      .type = event_type::key_down,
      .key = code
    });
  }};
  show_mission_preferences(
      display, resources, options, file, false, true, true,
      [&](framebuffer &frame, palette &p){
        frame.clear(13);
        p.colours.fill(0xff304050);
      },
      [&]{++applies;}, closed, cap,
      [&]{
        ++polls;
        if(polls == 2) {
          for(int i{0}; i < 9; ++i) {
            key(GLFW_KEY_TAB);
          }
          key(GLFW_KEY_ENTER);
        }
        // BUTTON 4: first press selects its row, second advances ATT TOGGLE to LINK WEAPON.
        if(polls == 6 || polls == 10) {
          hardware.buttons[3] = 1;
        }
        if(polls == 8 || polls == 12) {
          hardware.buttons[3] = 0;
        }
        if(polls == 15 || polls == 19) {
          key(GLFW_KEY_ESCAPE);
        }
        if(polls > 40) {
          throw std::runtime_error{"modal input loop did not close"};
        }
        return input.build(std::array<bool, 14>{}, 0, joystick.poll(), cap, options, {});
      },
      [&](int i){input.latch(i);});
  if(closed || options[20] != 13 || load_options(file)[20] != 13 || applies < 3) {
    throw std::runtime_error{"controller selection, stepping or persistence failed"};
  }
  std::filesystem::remove(file);
  std::cout << "Live preferences accept controller row selection, release and rebinding\n";
  return 0;
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return 1;
}

} // namespace earthsiege2

int main(int argc, char **argv) {
  return earthsiege2::run_test(argc, argv);
}

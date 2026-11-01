#include "platform/joystick.h"
#include "platform/mission_preferences.h"
#include <iostream>
#include <stdexcept>
using namespace earthsiege2;
int main(int argc, char **argv) try {
  if(argc != 3)
    throw std::runtime_error{"resources and save directory required"};
  sdl_context sdl;
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  joystick_device joystick;
  int index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_UNKNOWN, 4, 8, 1);
  if(index < 0)
    throw std::runtime_error{SDL_GetError()};
  auto device = SDL_JoystickOpen(index);
  auto cap = joystick.capabilities();
  if(!cap.present || cap.buttons != 8)
    throw std::runtime_error{"virtual capability block"};
  window display{1};
  resource_store resources{argv[1]};
  auto options = default_options();
  initialise_joystick_options(options, true);
  auto file = std::filesystem::path{argv[2]} / "prefs.cfg";
  joystick_input input;
  input.enter_modal();
  int polls{}, applies{};
  bool closed{};
  auto key = [](SDL_Keycode code) {
    SDL_Event e{};
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = code;
    if(SDL_PushEvent(&e) != 1)
      throw std::runtime_error{SDL_GetError()};
  };
  show_mission_preferences(
      display, resources, options, file, false, true, true,
      [&](framebuffer &frame, palette &p) {
        frame.clear(13);
        p.colours.fill(0xff304050);
      },
      [&] { ++applies; }, closed, cap,
      [&] {
        ++polls;
        if(polls == 2) {
          for(int i = 0; i < 9; ++i)
            key(SDLK_TAB);
          key(SDLK_RETURN);
        }
        // BUTTON 4: first press selects its row, second advances ATT TOGGLE to LINK WEAPON.
        if(polls == 6 || polls == 10)
          SDL_JoystickSetVirtualButton(device, 3, 1);
        if(polls == 8 || polls == 12)
          SDL_JoystickSetVirtualButton(device, 3, 0);
        if(polls == 15 || polls == 19)
          key(SDLK_ESCAPE);
        if(polls > 40)
          throw std::runtime_error{"modal input loop did not close"};
        return input.build(std::array<bool, 14>{}, 0, joystick.poll(), cap, options, {});
      },
      [&](int i) { input.latch(i); });
  SDL_JoystickClose(device);
  SDL_JoystickDetachVirtual(index);
  if(closed || options[20] != 13 || load_options(file)[20] != 13 || applies < 3)
    throw std::runtime_error{"controller selection, stepping or persistence failed"};
  std::filesystem::remove(file);
  std::cout << "Live preferences accept controller row selection, release and rebinding\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return 1;
}

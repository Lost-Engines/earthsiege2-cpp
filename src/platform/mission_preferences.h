#pragma once
#include <functional>
#include "platform/window.h"
#include "render/preferences_panel.h"
#include "simulation/demo_playback.h"
#include "simulation/device_input.h"
namespace earthsiege2 {
void show_mission_preferences(window &display, resource_store const &resources, game_options &options,
                              std::filesystem::path const &file, bool razor, bool sound, bool voice,
                              std::function<void(framebuffer &, palette &)> const &background,
                              std::function<void()> const &apply, bool &closed,
                              joystick_capabilities capabilities = {},
                              std::function<device_input()> const &poll_input = {},
                              std::function<void(int)> const &latch = {}, demo_playback *demo = nullptr);
} // namespace earthsiege2

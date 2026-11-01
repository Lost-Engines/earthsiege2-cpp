#pragma once
#include "platform/window.h"
#include "render/alert_panel.h"
#include "simulation/demo_playback.h"
#include "simulation/device_input.h"
#include <functional>
namespace earthsiege2 {
auto show_mission_alert(window &display, alert_art const &art, framebuffer const &background,
                        palette const &colours, int status, bool &closed,
                        std::optional<std::vector<std::string>> const &text = {},
                        std::function<device_input()> const &poll_input = {},
                        std::function<void(int)> const &latch = {}, demo_playback *demo = nullptr) -> int;
} // namespace earthsiege2

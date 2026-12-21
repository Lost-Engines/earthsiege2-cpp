#pragma once
#include <functional>
#include "platform/joystick.h"
#include "platform/window.h"
#include "resources/mission.h"
#include "resources/resource_store.h"
#include "resources/save_game.h"
#include "resources/squad.h"
#include "simulation/device_input.h"
#include "simulation/preferences.h"
namespace earthsiege2 {
class audio_output;
class sample_output;
class demo_playback;
// Diagnostic access to the same device and composed-frame boundaries used live.
class cockpit_panels;
struct mission_scene;
class mission_runtime;
struct combat_event;
struct view_camera;
struct mission_probe {
  // Optional host-audio boundary for deterministic sound-enabled captures.
  sample_output *audio{nullptr};
  std::function<void(mission_scene const &, mission_runtime &,
                     device_input const &, bool, int)>
      tick;
  joystick_source joystick;
  std::function<device_input(uint64_t)> input;
  std::function<void(uint64_t, view_camera const &)> camera;
  std::function<void(uint64_t, framebuffer const &, palette const &)> frame;
  std::function<void(uint64_t, combat_event const &, model_transform const &)> sound;
  std::function<void(uint64_t, random_state const &, cockpit_panels const &)> presentation;
};
struct mission_window_result {
  bool closed{false};
  bool ended{false};
  int status{-1};
  size_t demo_records{0};
  std::optional<mission_results> results;
  std::array<int16_t, 1000> flags{};
  game_options options{default_options()};
};
auto play_mission(window &display, resource_store const &resources, mission_script const &script,
                  std::span<squad_member const> squad, std::span<int16_t const, 1000> flags,
                  unsigned int frames = 0, std::filesystem::path const &screenshot = {},
                  audio_output *audio = nullptr, game_options options = default_options(),
                  std::filesystem::path const &preferences_file = {},
                  std::span<std::string const> mission_text = {}, bool developer = false,
                  int music_launch = 0, demo_playback *demo = nullptr, mission_probe const *probe = nullptr)
->mission_window_result;
} // namespace earthsiege2

#pragma once
#include "platform/window.h"
#include "resources/mission.h"
#include "resources/resource_store.h"
#include "resources/save_game.h"
#include "resources/squad.h"
#include "simulation/preferences.h"
namespace earthsiege2 {
class audio_output;
class demo_playback;
struct mission_window_result {
  bool closed{}, ended{};
  int status{-1};
  size_t demo_records{};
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
                  int music_launch = 0, demo_playback *demo = nullptr) -> mission_window_result;
} // namespace earthsiege2

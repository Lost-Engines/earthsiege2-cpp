#pragma once
#include "platform/window.h"
#include "resources/mission.h"
#include "resources/resource_store.h"
#include "resources/squad.h"
namespace earthsiege2 {
struct mission_window_result {
  bool closed{}, ended{};
  int status{-1};
};
auto play_mission(window &display, resource_store const &resources, mission_script const &script,
                  std::span<squad_member const> squad, std::span<int16_t const, 1000> flags,
                  unsigned int frames = 0, std::filesystem::path const &screenshot = {})
    -> mission_window_result;
} // namespace earthsiege2

#pragma once
#include "resources/model.h"
#include <span>
namespace earthsiege2 {
struct developer_subject {
  int id{};
  bool herc{};
  int16_t side{};
  bool waiting{}, destroyed{};
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
};
struct developer_state {
  bool frozen{}, step{};
  int16_t component{}, move_step{2000}, turn_step{2000};
};
struct developer_action {
  bool handled{};
  int moved{-1}, damaged{-1};
  int16_t component{}, amount{};
  int attacker{-1};
};
// Subjects retain the original live-object order. Damage is delivered by the caller.
auto developer_command(developer_state &state, int key, bool enabled, bool playback, bool recording,
                       std::span<developer_subject> subjects, int player, int viewed) -> developer_action;
} // namespace earthsiege2

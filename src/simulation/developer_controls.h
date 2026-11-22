#pragma once
#include <span>
#include "resources/model.h"
namespace earthsiege2 {
struct developer_subject {
  int id{0};
  bool herc{false};
  int16_t side{0};
  bool waiting{false};
  bool destroyed{false};
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
};
struct developer_state {
  bool frozen{false};
  bool step{false};
  int16_t component{0};
  int16_t move_step{2000};
  int16_t turn_step{2000};
};
struct developer_action {
  bool handled{false};
  int moved{-1};
  int damaged{-1};
  int16_t component{0};
  int16_t amount{0};
  int attacker{-1};
};
// Subjects retain the original live-object order. Damage is delivered by the caller.
auto developer_command(developer_state &state, int key, bool enabled, bool playback, bool recording,
                       std::span<developer_subject> subjects, int player, int viewed)->developer_action;
} // namespace earthsiege2

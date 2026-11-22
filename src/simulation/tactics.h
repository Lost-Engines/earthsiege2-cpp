#pragma once
#include "simulation/targeting.h"
namespace earthsiege2 {
enum class combat_tactic {
  attacking,
  flanking,
  facing_off,
  driving_off,
  attacking_base,
  attacking_flyer
};
struct tactical_unit : combatant {
  int16_t standing{0};
  int16_t required_tier{0};
  int16_t tier{0};
  int16_t armament{0};
  int standing_target{-1};
  int32_t recent_damage{0};
};
struct tactical_state {
  int16_t saved_approach{0};
  int16_t unused{0};
  int16_t breakoff{0};
  int16_t interval{0};
  bool square{false};
  auto operator==(tactical_state const &) const->bool = default;
};
struct tactical_geometry {
  int16_t bearing{0};
  int16_t error{0};
  int16_t absolute{0};
  int16_t aspect{0};
  int16_t absolute_aspect{0};
  int32_t range{0};
  int16_t approach{0};
  int32_t near{15000};
  int32_t far{30000};
  auto operator==(tactical_geometry const &) const->bool = default;
};
struct tactical_decision {
  tactical_geometry before;
  tactical_geometry after;
  steering_command movement;
  int16_t aim_aspect{0};
};
auto combat_geometry(tactical_unit const &self, tactical_unit const &target)->tactical_geometry;
auto think_combat(combat_tactic tactic, tactical_unit const &self, tactical_unit const &target,
                  tactical_state &state, int16_t delta)->tactical_decision;
// Evaluate against live state after locomotion and weapon fire have completed.
auto finish_combat(combat_tactic tactic, tactical_unit &self, tactical_unit const &target,
                   int32_t range)->bool;
} // namespace earthsiege2

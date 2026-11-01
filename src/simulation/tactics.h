#pragma once
#include "simulation/targeting.h"
namespace earthsiege2 {
enum class combat_tactic { attacking, flanking, facing_off, driving_off, attacking_base, attacking_flyer };
struct tactical_unit : combatant {
  int16_t standing{}, required_tier{}, tier{}, armament{};
  int standing_target{-1};
  int32_t recent_damage{};
};
struct tactical_state {
  int16_t saved_approach{}, unused{}, breakoff{}, interval{};
  bool square{};
  auto operator==(tactical_state const &) const -> bool = default;
};
struct tactical_geometry {
  int16_t bearing{}, error{}, absolute{}, aspect{}, absolute_aspect{};
  int32_t range{};
  int16_t approach{};
  int32_t near{15000}, far{30000};
  auto operator==(tactical_geometry const &) const -> bool = default;
};
struct tactical_decision {
  tactical_geometry before, after;
  steering_command movement;
  int16_t aim_aspect{};
};
auto combat_geometry(tactical_unit const &self, tactical_unit const &target) -> tactical_geometry;
auto think_combat(combat_tactic tactic, tactical_unit const &self, tactical_unit const &target,
                  tactical_state &state, int16_t delta) -> tactical_decision;
// Evaluate against live state after locomotion and weapon fire have completed.
auto finish_combat(combat_tactic tactic, tactical_unit &self, tactical_unit const &target,
                   int32_t range) -> bool;
} // namespace earthsiege2

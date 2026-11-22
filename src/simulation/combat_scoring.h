#pragma once
#include "simulation/targeting.h"
namespace earthsiege2 {
struct kill_record {
  std::array<int16_t, 4> kills{};
  bool scored{false};
};
struct credit_report {
  int attacker_message{-1};
  int victim_message{-1};
  bool squadmate_downed{false};
};
auto credit_neutralisation(kill_record &score, combatant const &attacker, combatant const &victim,
                           combatant const *player, bool was_immobilised)->credit_report;
} // namespace earthsiege2

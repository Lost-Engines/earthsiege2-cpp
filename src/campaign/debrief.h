#pragma once
#include "campaign/career.h"
#include "campaign/economy.h"

namespace earthsiege2 {
struct debrief_report {
  int16_t pilots_lost{0};
  int16_t machines_scrapped{0};
  int32_t repair_cost{0};
  int32_t weapon_build_cost{0};
  int weapons_granted{0};
  std::optional<mission_debrief> narrative;
};
auto process_debrief(resource_store const &resources, campaign_catalog const &catalog,
                     campaign_economy const &economy, saved_game &game, mission_results const &results,
                     bool campaign, int repair_mode, bool manual_build, random_state &random)
->debrief_report;
} // namespace earthsiege2

#pragma once
#include "resources/campaign_catalog.h"
#include "resources/mission.h"

namespace earthsiege2 {

auto start_career(campaign_catalog const &catalog, std::string name, int16_t skill, random_state &random)->saved_game;
auto load_career_mission(resource_store const &resources, campaign_catalog const &catalog, saved_game &game, random_state &random)->mission_compilation;
struct campaign_advance {
  int16_t state{0};
  int16_t transfer_bay{-1};
  int16_t withdraw_chassis{-1};
};
auto advance_career(saved_game &game, campaign_catalog const &catalog, bool won)->campaign_advance;
void promote_pilot(pilot_record &pilot, bool is_player);
void unlock_chassis(saved_game &game);
auto grant_weapons(saved_game &game)->int;

} // namespace earthsiege2

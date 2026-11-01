#pragma once
#include "campaign/career.h"
namespace earthsiege2 {
struct practice_options {
  int16_t mission{}, chassis{}, skill{}, night{}, unlimited{}, invulnerable{};
};
auto start_practice(resource_store const &resources, campaign_catalog const &catalog, saved_game &game,
                    random_state &random, practice_options options) -> mission_compilation;
} // namespace earthsiege2

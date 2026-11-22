#pragma once
#include "campaign/career.h"
namespace earthsiege2 {
struct practice_options {
  int16_t mission{0};
  int16_t chassis{0};
  int16_t skill{0};
  int16_t night{0};
  int16_t unlimited{0};
  int16_t invulnerable{0};
};
auto start_practice(resource_store const &resources, campaign_catalog const &catalog, saved_game &game,
                    random_state &random, practice_options options)->mission_compilation;
} // namespace earthsiege2

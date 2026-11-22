#pragma once
#include "resources/resource_store.h"
#include "resources/save_game.h"

namespace earthsiege2 {
struct weapon_catalog_entry {
  std::string code;
  int16_t price_tons{0};
  int16_t rank{0};
  uint8_t unlocked{0};
};
struct career_stage {
  int16_t world{0};
  std::vector<std::string> missions;
};
struct campaign_catalog {
  std::array<weapon_catalog_entry, 33> weapons;
  std::vector<weapon_unit> initial_stock;
  std::array<std::array<int16_t, 8>, 9> chassis{};
  std::array<std::optional<hangar_machine>, 8> initial_hangar;
  std::array<hangar_machine, 9> practice_fits;
  std::vector<career_stage> stages;
  std::vector<std::string> names;
  explicit campaign_catalog(resource_store const &resources);
};
auto weapon_category(int16_t weapon)->int16_t;
auto new_weapon_unit(int16_t weapon, int16_t condition = 100)->weapon_unit;
} // namespace earthsiege2

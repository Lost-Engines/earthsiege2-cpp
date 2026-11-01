#pragma once
#include "resources/campaign_catalog.h"

namespace earthsiege2 {
auto overall_condition(hangar_machine const &machine) -> int16_t;
auto external_condition(hangar_machine const &machine, size_t group) -> int16_t;
void add_stock(saved_game &game, weapon_unit unit);

class campaign_economy {
  campaign_catalog const &catalog;
  std::array<std::array<int16_t, 6>, 9> external{};
  std::array<std::array<int16_t, 9>, 9> internal{};
  std::array<int16_t, 33> weapons{};

public:
  campaign_economy(resource_store const &resources, campaign_catalog const &catalog);
  auto weapon_price(int16_t id) const -> int32_t;
  auto repair_cost(hangar_machine const &machine, int16_t target) const -> int32_t;
  auto item_condition(hangar_machine const &machine, int category, int index) const -> int16_t;
  auto item_repair_cost(hangar_machine const &machine, int category, int index) const -> int32_t;
  auto repair_item(hangar_machine &machine, int category, int index) const -> int32_t;
  auto repair_all(hangar_machine &machine) const -> int32_t;
  auto stock_scrap_value(saved_game const &game, int weapon) const -> int32_t;
  auto scrap_stock(saved_game &game, int weapon) const -> int32_t;
  auto auto_repair(hangar_machine &machine, int32_t budget) const -> int32_t;
  auto scrap_value(hangar_machine const &machine) const -> int32_t;
  void strip_mounts(saved_game &game, hangar_machine &machine) const;
  auto scrap_hangar(saved_game &game, size_t bay) const -> int32_t;
  void fit_weapon(saved_game &game, size_t bay, size_t slot, int16_t weapon) const;
  auto queued_total(saved_game const &game) const -> int32_t;
  auto enqueue(saved_game &game, int16_t weapon) const -> bool;
  void dequeue(saved_game &game, int16_t weapon) const;
  auto deliver_queue(saved_game &game) const -> int32_t;
  void refresh_queue(saved_game &game, bool manual_build) const;
  void advance_builds(saved_game &game) const;
  auto order_chassis(saved_game &game, size_t bay, int16_t type) const -> int32_t;
};
} // namespace earthsiege2

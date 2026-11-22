#pragma once
#include "resources/save_game.h"
#include "simulation/damage.h"
namespace earthsiege2 {
struct result_mount {
  int16_t weapon{0};
  uint8_t slot{0};
};
struct result_actor {
  component_health const *health{nullptr};
  damage_table const *table{nullptr};
  int16_t salvage_scale{0};
  int side{0};
  bool destroyed{false};
  bool immobile{false};
  bool no_salvage{false};
  std::array<int16_t, 4> kills{};
  std::vector<result_mount> mounts;
};
auto salvage_condition(int16_t reading)->int16_t;
auto machine_conditions(component_health const &health, damage_table const &table)->std::array<int16_t, 33>;
auto weighted_armour_remaining(component_health const &health, damage_table const &table)->int32_t;
auto wreck_salvage(result_actor const &actor, std::vector<std::array<int16_t, 2>> &weapons)->int32_t;
// Actors are in original allocation order; squad entries refer to that list.
// Wrecks are collected in reverse order after mounts recovered during combat.
auto collect_mission_results(bool success, int16_t bonus, std::span<result_actor const> actors, size_t player,
                             std::span<size_t const> squad,
                             std::span<std::array<int16_t, 2> const> recovered = {})->mission_results;
} // namespace earthsiege2

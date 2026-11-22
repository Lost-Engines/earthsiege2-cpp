#pragma once
#include <optional>
#include "resources/squad.h"

namespace earthsiege2 {

// Strings retain their original single-byte encoding, including in saved games.
struct pilot_record {
  int16_t roster{}, name_index{};
  std::string name;
  int16_t bay{-1};
  uint8_t active{};
  int16_t skill{}, position{-1}, rank{}, condition{100};
  int16_t herc_kills{}, flyer_kills{}, base_kills{};
  int16_t career_herc_kills{}, career_flyer_kills{}, career_base_kills{}, missions{};
};

struct weapon_unit {
  int16_t weapon{-1}, category{-1}, fitted_condition{100}, condition{100}, ammunition{5};
};
struct weapon_stock {
  uint8_t unlocked{};
  std::vector<weapon_unit> units;
};
struct hangar_machine {
  int16_t type{}, index{};
  std::array<int16_t, 33> condition{};
  int16_t progress{}, build_missions{};
  std::vector<std::optional<weapon_unit>> mounts;
};
struct career_record {
  int16_t stage{}, mission{}, objective_count{};
  std::array<int16_t, 10> objectives{};
  int16_t briefing_count{};
  std::array<int16_t, 30> briefing{};
  int16_t intelligence_count{};
  std::array<int16_t, 30> intelligence{};
  int16_t movie{};
};
struct saved_game {
  std::array<weapon_stock, 33> inventory;
  int16_t free_build_slots{};
  std::array<std::array<int16_t, 2>, 5> build_queue{};
  career_record career;
  std::array<pilot_record, 36> roster;
  // First three: selected member of each squad. Last three: next replacement.
  std::array<int16_t, 6> members{};
  int16_t positions{}, strength{};
  pilot_record player;
  std::array<std::optional<hangar_machine>, 8> hangar;
  std::array<int16_t, 9> availability{};
  int32_t salvage{};
  std::array<int16_t, 1000> flags{};
  int16_t state{};
  std::array<uint8_t, 20> retained{};
  std::vector<uint8_t> trailing_data;
};

auto read_save(bytes data)->saved_game;
auto write_save(saved_game const &game)->std::vector<uint8_t>;
// Original linked-list insertion reverses stock order on load. Keep that runtime
// operation separate from the byte-preserving file reader.
void restore_stock_order(saved_game &game);
auto export_squad(saved_game const &game)->squad_data;

struct mission_results {
  int16_t outcome{};
  int32_t salvage{};
  std::vector<std::array<int16_t, 2>> recovered_weapons;
  struct machine {
    std::array<int16_t, 33> condition{};
    int16_t herc_kills{}, base_kills{}, flyer_kills{};
  };
  std::vector<machine> machines;
  std::vector<uint8_t> trailing_data;
};
auto read_results(bytes data, size_t machines)->mission_results;
auto write_results(mission_results const &results)->std::vector<uint8_t>;

} // namespace earthsiege2

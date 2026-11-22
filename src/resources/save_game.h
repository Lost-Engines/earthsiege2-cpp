#pragma once
#include <optional>
#include "resources/squad.h"

namespace earthsiege2 {

// Strings retain their original single-byte encoding, including in saved games.
struct pilot_record {
  int16_t roster{0};
  int16_t name_index{0};
  std::string name;
  int16_t bay{-1};
  uint8_t active{0};
  int16_t skill{0};
  int16_t position{-1};
  int16_t rank{0};
  int16_t condition{100};
  int16_t herc_kills{0};
  int16_t flyer_kills{0};
  int16_t base_kills{0};
  int16_t career_herc_kills{0};
  int16_t career_flyer_kills{0};
  int16_t career_base_kills{0};
  int16_t missions{0};
};

struct weapon_unit {
  int16_t weapon{-1};
  int16_t category{-1};
  int16_t fitted_condition{100};
  int16_t condition{100};
  int16_t ammunition{5};
};
struct weapon_stock {
  uint8_t unlocked{0};
  std::vector<weapon_unit> units;
};
struct hangar_machine {
  int16_t type{0};
  int16_t index{0};
  std::array<int16_t, 33> condition{};
  int16_t progress{0};
  int16_t build_missions{0};
  std::vector<std::optional<weapon_unit>> mounts;
};
struct career_record {
  int16_t stage{0};
  int16_t mission{0};
  int16_t objective_count{0};
  std::array<int16_t, 10> objectives{};
  int16_t briefing_count{0};
  std::array<int16_t, 30> briefing{};
  int16_t intelligence_count{0};
  std::array<int16_t, 30> intelligence{};
  int16_t movie{0};
};
struct saved_game {
  std::array<weapon_stock, 33> inventory;
  int16_t free_build_slots{0};
  std::array<std::array<int16_t, 2>, 5> build_queue{};
  career_record career;
  std::array<pilot_record, 36> roster;
  // First three: selected member of each squad. Last three: next replacement.
  std::array<int16_t, 6> members{};
  int16_t positions{0};
  int16_t strength{0};
  pilot_record player;
  std::array<std::optional<hangar_machine>, 8> hangar;
  std::array<int16_t, 9> availability{};
  int32_t salvage{0};
  std::array<int16_t, 1000> flags{};
  int16_t state{0};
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
  int16_t outcome{0};
  int32_t salvage{0};
  std::vector<std::array<int16_t, 2>> recovered_weapons;
  struct machine {
    std::array<int16_t, 33> condition{};
    int16_t herc_kills{0};
    int16_t base_kills{0};
    int16_t flyer_kills{0};
  };
  std::vector<machine> machines;
  std::vector<uint8_t> trailing_data;
};
auto read_results(bytes data, size_t machines)->mission_results;
auto write_results(mission_results const &results)->std::vector<uint8_t>;

} // namespace earthsiege2

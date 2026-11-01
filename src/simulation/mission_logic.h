#pragma once
#include "resources/mission.h"
#include <functional>
#include <span>
namespace earthsiege2 {
enum class counter_source { action, objective, out_of_action };
void update_mission_counters(std::span<int16_t, 1000> flags, std::span<int16_t const> refs,
                             std::span<int16_t const> operations, counter_source source);
// Actions latch before their counter/message side effects. Messages repeat once
// per non-negative counter reference, including operations that do not write.
auto activate_mission_action(mission_record const &record, bool &activated, std::span<int16_t, 1000> flags,
                             std::function<void(int)> const &message) -> bool;
auto mission_area_contains(mission_script const &script, mission_record const &area,
                           vec3<int32_t> const &point) -> bool;
struct objective_state {
  bool satisfied{}, counters_applied{};
};
struct objective_result {
  int16_t status{};
  int outstanding{-1};
};
using objective_query = std::function<std::optional<bool>(mission_record const &)>;
auto evaluate_mission_objectives(std::span<mission_record const> records, std::span<objective_state> state,
                                 std::span<int16_t, 1000> flags, objective_query const &query,
                                 bool player_clear) -> objective_result;
} // namespace earthsiege2

#pragma once
#include <functional>
#include <span>
#include "resources/mission.h"
namespace earthsiege2 {
enum class counter_source {
  action,
  objective,
  out_of_action
};
void update_mission_counters(std::span<int16_t, 1000> flags, std::span<int16_t const> refs,
                             std::span<int16_t const> operations, counter_source source);
// Actions latch before their counter/message side effects. Messages repeat once
// per non-negative counter reference, including operations that do not write.
auto activate_mission_action(mission_record const &record, bool &activated, std::span<int16_t, 1000> flags,
                             std::function<void(int)> const &message)->bool;
auto mission_area_contains(mission_script const &script, mission_record const &area,
                           vec3<int32_t> const &point)->bool;
struct objective_state {
  bool satisfied{false};
  bool counters_applied{false};
};
struct objective_result {
  int16_t status{0};
  int outstanding{-1};
};
using objective_query = std::function<std::optional<bool>(mission_record const &)>;
auto evaluate_mission_objectives(std::span<mission_record const> records, std::span<objective_state> state,
                                 std::span<int16_t, 1000> flags, objective_query const &query,
                                 bool player_clear)->objective_result;
struct player_objective_state {
  bool target_announced{false};
  bool goal_reached{false};
  bool datalink_complete{false};
  int link_step{0};
  int32_t link_countdown{0};
};
struct player_objective_input {
  bool leader{true};
  bool closing_route{false};
  bool selected_order_target{false};
  bool subject_dead{false};
  bool subject_waiting{false};
  int kind{0};
  vec3<int32_t> position{};
  vec3<int32_t> goal{};
  std::optional<vec3<int32_t>> waypoint;
  std::optional<vec3<int32_t>> subject;
  int16_t heading{0};
  int16_t twist{0};
};
struct player_objective_result {
  bool advance_route{false};
  std::vector<int> messages;
};
auto tick_player_objectives(player_objective_state &state, player_objective_input const &input, int16_t delta)
->player_objective_result;
} // namespace earthsiege2

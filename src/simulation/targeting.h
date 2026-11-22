#pragma once
#include "simulation/navigation.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
// Original combat class order differs from the resource-loader actor_kind.
enum class combat_kind : int16_t {
  herc,
  structure,
  aircraft,
  other
};
struct combatant {
  int id{0};
  int group{0};
  combat_kind kind{};
  vec3<int32_t> position{};
  int16_t heading{0};
  int16_t twist{0};
  int16_t side{0};
  int16_t rating{0};
  int16_t holders{0};
  int target{-1};
  bool radar{false};
  bool destroyed{false};
  bool immobile{false};
  bool collapsed{false};
  bool unarmed{false};
  bool invulnerable{false};
  bool player{false};
  bool courtesy{false};
  bool leader_player{false};
  bool descriptor{true};
  bool committed{false};
  // Mission engagement (+0x9e) persists independently of the AI descriptor flag.
  bool engaged{false};
  std::vector<int> contacts;
  int16_t order_verb{0};
  int16_t order_kind{-1};
  int order_target{-1};
  int order_group{-1};
  int resolved_order_target{-1};
};
auto combat_distance(combatant const &a, combatant const &b)->int32_t;
auto known_contact(combatant const &observer, combatant const &target)->bool;
auto player_targetable(combatant const &observer, combatant const &target, bool short_range = false)->bool;
auto designated_target(combatant const &observer, combatant const &target)->bool;
auto ai_targetable(combatant const &observer, combatant const &target, int16_t mask, int16_t objective,
                   int selected)->bool;
auto forward_target(combatant const &observer, combatant const &target, bool spectator = false)->bool;
auto nearest_player_target(std::span<combatant const> objects, combatant const &observer,
                           bool short_range = false)->int;
auto player_shortlist(std::span<combatant const> objects, combatant const &observer, bool short_range = false,
                      combatant const *gate_observer = nullptr, bool spectator = false)->std::vector<int>;
auto cycle_target(std::span<int const> shortlist, int old_head, int selection)->int;
auto relative_rating(combatant const &observer, combatant const &target, random_state &random)->int;
struct target_score {
  int id{0};
  int16_t tier{0};
  int16_t score{0};
  auto operator==(target_score const &) const->bool = default;
};
struct target_acquisition {
  int winner{-1};
  std::vector<target_score> scores;
};
auto acquire_target(std::span<combatant const> objects, combatant const &observer, int16_t mask,
                    int16_t limit, random_state &random, int16_t objective = 0, int selected = -1)
->target_acquisition;
} // namespace earthsiege2

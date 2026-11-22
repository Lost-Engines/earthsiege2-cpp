#pragma once
#include <functional>
#include "resources/herc.h"
#include "resources/projectiles.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
auto ammunition_weapon(int16_t id)->bool;
auto equipment_pod(int16_t id)->bool;
struct weapon_state {
  int16_t id{0};
  int16_t subtype{0};
  int16_t projectile{-1};
  bool destroyed{false};
  bool recent{false};
  bool next_recent{false};
  bool charging{false};
  int16_t refire{0};
  int16_t rounds{0};
  int16_t target{960};
  int16_t charge{960};
  int32_t rate{20};
  int32_t remaining_ammo{0};
  int16_t refire_scale{1024};
  int16_t cached_damage{0};
  bool model_present{true};
  bool turbo_engaged{false};
  int32_t gauge_position{960};
  bool power_changed{true};
  bool next_power_changed{true};
};
auto make_weapon(int16_t id, int16_t subtype, std::span<weapon_template const> types,
                 std::span<projectile_type const> projectiles)->weapon_state;
// The local cockpit's slider feeds the requested charge back into the mount.
void push_energy_gauge(weapon_state &weapon);
void push_ammo_gauge(weapon_state &weapon, int16_t delta);
void adjust_weapon_power(weapon_state &weapon, int change);
auto charge_turbo(weapon_state &weapon, int16_t budget)->int16_t;
auto weapon_spent(weapon_state const &weapon)->bool;
auto weapon_ready(weapon_state const &weapon, weapon_template const &type)->bool;
auto weapon_in_range(weapon_template const &type, int32_t distance)->bool;
auto ammunition_kind(weapon_state const &weapon, std::span<projectile_type const> types)->int16_t;
auto charge_weapon(weapon_state &weapon, int16_t budget, bool drain, int16_t delta)->int16_t;
struct weapon_choice_context {
  int32_t range{0};
  std::array<bool, 5> locks{};
  int16_t fear{0};
  int16_t front_shield{0};
  int16_t silence{0};
  int16_t target_kind{0};
  int16_t poll{0};
  bool radar{false};
  bool unarmed{false};
};
struct weapon_score {
  size_t slot{0};
  int32_t score{0};
  auto operator==(weapon_score const &) const->bool = default;
};
struct weapon_choice {
  std::optional<size_t> slot;
  std::vector<weapon_score> scores;
};
auto choose_weapon(std::span<weapon_state const> weapons, std::span<weapon_template const> types,
                   std::span<projectile_type const> projectiles, weapon_choice_context &context,
                   random_state &random)->weapon_choice;
// The callback runs at the original destruction point, before further condition RNG draws.
auto weapon_condition(weapon_state &weapon, projectile_type const *projectile, int16_t before, int16_t after,
                      random_state &random, std::function<void()> const &destroy = {})->bool;
} // namespace earthsiege2

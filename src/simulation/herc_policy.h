#pragma once
#include "simulation/behaviour.h"
#include "simulation/damage.h"
#include "simulation/targeting.h"
namespace earthsiege2 {
struct herc_policy_state {
  behaviour brain;
  int16_t standing{}, aim_component{-1}, fear{}, radar_silence{};
  int standing_target{-1};
  bool keep_target{}, force_radar{}, radar_enabled{}, changed{};
  int32_t retarget{}, complaint{}, under_fire{}, accumulated{};
};
struct policy_health {
  damage_table const *table{};
  component_health const *components{};
  int16_t weapon_count{}, mobility{}, armament{};
  bool legs_damaged{}, legs_crippled{};
  std::optional<int16_t> targeting_damage;
};
// Decision boundaries are shared by the original-code fixture and live mission.
// In a mission, reassess dispatches recursively to eligible group members.
class herc_policy_world {
public:
  virtual ~herc_policy_world() = default;
  virtual auto actors() const -> std::span<size_t const> = 0;
  virtual auto members(size_t id) const -> std::span<size_t const> = 0;
  virtual auto unit(size_t id) -> combatant & = 0;
  virtual auto policy(size_t id) -> herc_policy_state & = 0;
  virtual auto health(size_t id) const -> policy_health = 0;
  virtual void install(size_t id, herc_state state) = 0;
  virtual void select(size_t id, int target) = 0;
  virtual void initial(size_t id) = 0;
  virtual void reassess(size_t id) = 0;
  virtual void ordered(size_t id, int target) = 0;
  virtual auto acquire(size_t id, int16_t mask, int16_t cone) -> int = 0;
  virtual auto goal(size_t id) -> vec3<int32_t> = 0;
  virtual auto defence(size_t id, vec3<int32_t> const &post) -> int = 0;
  virtual void contact(size_t id, int target) = 0;
  virtual void message(size_t id, int message) = 0;
};
auto herc_fear(policy_health const &health) -> int16_t;
auto check_retreat(size_t id, herc_policy_world &world) -> bool;
void select_aim_component(size_t id, random_state &random, herc_policy_world &world);
void reassess_herc(size_t id, random_state &random, herc_policy_world &world);
void react_to_fire(size_t id, int attacker, int16_t damage, int player, random_state &random,
                   herc_policy_world &world);
void tick_herc_policy(herc_policy_state &state, int16_t delta);
} // namespace earthsiege2

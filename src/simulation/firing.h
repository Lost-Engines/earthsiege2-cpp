#pragma once
#include "simulation/model_math.h"
#include "simulation/weapons.h"
namespace earthsiege2 {
auto world_travel_speed(int16_t speed, bool flyer)->int16_t;
// The original AI keep-out points exist only when the player's trigger fires.
auto player_firing_line(vec3<int32_t> const &position, int16_t heading, int16_t twist,
                        std::optional<vec3<int32_t>> target, bool fired)->std::vector<vec2<int32_t>>;

struct firing_state {
  uint8_t mounting{4};
  vec3<int16_t> offset{};
  vec2<int16_t> aim{};
  bool selectable{true};
  bool flash{false};
  bool deferred{false};
  bool spinning{false};
  bool latched{false};
  uint16_t cell{0};
  uint16_t cells{1};
  int16_t spin_timer{0};
};
enum class shot_kind {
  bullet,
  powered,
  rocket,
  beam
};
struct shot_request {
  shot_kind kind{};
  int16_t projectile{-1};
  int16_t subtype{0};
  int16_t power{0};
  int16_t speed{0};
  int owner{0};
  model_transform frame;
  vec3<int16_t> angles{};
  int32_t range{0};
};
struct firing_context {
  model_transform world;
  model_transform bone;
  int owner{0};
  bool unlimited{false};
  int16_t travel_speed{0};
};
auto fire_weapon(weapon_state &weapon, firing_state &state, weapon_template const &type,
                 std::span<projectile_type const> projectiles, firing_context const &context)
->std::vector<shot_request>;
auto hold_trigger(weapon_state const &weapon, firing_state &state, bool pressed)->bool;
struct trigger_state {
  bool single{true};
  std::array<int16_t, 2> eo{};
};
struct trigger_result {
  bool fired{false};
  std::vector<shot_request> shots;
};
auto trigger_weapon(std::span<weapon_state> weapons, std::span<firing_state> states,
                    std::span<weapon_template const> types, std::span<projectile_type const> projectiles,
                    std::span<model_transform const> bones, model_transform const &world, size_t selected,
                    std::optional<size_t> linked, trigger_state &trigger, bool pressed, bool unlimited,
                    int owner, int16_t travel_speed = 0)->trigger_result;
// Called around a mount's power update, in the same priority order as charging.
void begin_firing_tick(weapon_state const &weapon, firing_state &state, int16_t delta);
auto end_firing_tick(weapon_state &weapon, firing_state &state, weapon_template const &type,
                     std::span<projectile_type const> projectiles, firing_context const &context)
->std::vector<shot_request>;
} // namespace earthsiege2

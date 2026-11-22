#pragma once
#include "simulation/firing.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
struct structure_target {
  vec3<int32_t> position{};
  vec3<int16_t> aim{};
  int16_t speed{0};
  int16_t heading{0};
};
struct tower_state {
  int target{-1};
  int16_t retarget{0};
  int16_t window{0};
  int16_t refire{0};
  int16_t flash_timer{0};
  bool open{false};
  uint16_t cell{0};
  vec2<int16_t> angles{};
  vec2<int16_t> rates{};
};
struct tower_context {
  model_transform world;
  int16_t heading{0};
  int16_t armament{0};
  int16_t projectile_speed{0};
  int16_t cells{0};
  int16_t flash_interval{0};
  int16_t delta{0};
};
struct transport_weapon {
  int16_t pitch{0};
  int16_t yaw{0};
  int32_t range{0};
  vec3<int32_t> offset{};
  int16_t refire{0};
};
auto read_transport_weapons(bytes data)->std::vector<transport_weapon>;
struct transport_slot {
  int16_t refire{0};
  int16_t window{0};
  bool open{false};
};
struct transport_station {
  int16_t retarget{0};
  int target{-1};
  std::array<transport_slot, 3> slots;
};
struct transport_state {
  bool disarmed{false};
  std::array<transport_station, 3> stations;
};
struct transport_context {
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
  std::span<int16_t const> damage;
  std::span<int16_t const> maxima;
  std::span<transport_weapon const, 3> weapons;
  int32_t beam_range{0};
  int16_t beam_power{0};
  int16_t delta{0};
};
class structure_weapon_world {
public:
  virtual ~structure_weapon_world() = default;
  virtual auto acquire(int16_t mask, int16_t cone, int16_t heading)->int = 0;
  virtual auto target(int id)->structure_target = 0;
  virtual void select(int id) = 0;
  virtual void seek(int sequence, uint16_t fraction) = 0;
  virtual void pose() = 0;
  virtual auto turret_frame()->model_transform = 0;
  virtual void fire(shot_request const &shot, int target) = 0;
};
void seek_tower(tower_state &state, vec3<int16_t> const &error, structure_weapon_world &world);
void tick_tower(tower_state &state, tower_context const &context, random_state &random,
                structure_weapon_world &world);
void tick_transport(transport_state &state, transport_context const &context, random_state &random,
                    structure_weapon_world &world);
} // namespace earthsiege2

#pragma once
#include "simulation/firing.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
struct structure_target {
  vec3<int32_t> position{};
  vec3<int16_t> aim{};
  int16_t speed{}, heading{};
};
struct tower_state {
  int target{-1};
  int16_t retarget{}, window{}, refire{}, flash_timer{};
  bool open{};
  uint16_t cell{};
  vec2<int16_t> angles{}, rates{};
};
struct tower_context {
  model_transform world;
  int16_t heading{}, armament{}, projectile_speed{}, cells{}, flash_interval{}, delta{};
};
struct transport_weapon {
  int16_t pitch{}, yaw{};
  int32_t range{};
  vec3<int32_t> offset{};
  int16_t refire{};
};
auto read_transport_weapons(bytes data) -> std::vector<transport_weapon>;
struct transport_slot {
  int16_t refire{}, window{};
  bool open{};
};
struct transport_station {
  int16_t retarget{};
  int target{-1};
  std::array<transport_slot, 3> slots;
};
struct transport_state {
  bool disarmed{};
  std::array<transport_station, 3> stations;
};
struct transport_context {
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
  std::span<int16_t const> damage, maxima;
  std::span<transport_weapon const, 3> weapons;
  int32_t beam_range{};
  int16_t beam_power{}, delta{};
};
class structure_weapon_world {
public:
  virtual ~structure_weapon_world() = default;
  virtual auto acquire(int16_t mask, int16_t cone, int16_t heading) -> int = 0;
  virtual auto target(int id) -> structure_target = 0;
  virtual void select(int id) = 0;
  virtual void seek(int sequence, uint16_t fraction) = 0;
  virtual void pose() = 0;
  virtual auto turret_frame() -> model_transform = 0;
  virtual void fire(shot_request const &shot, int target) = 0;
};
void seek_tower(tower_state &state, vec3<int16_t> const &error, structure_weapon_world &world);
void tick_tower(tower_state &state, tower_context const &context, random_state &random,
                structure_weapon_world &world);
void tick_transport(transport_state &state, transport_context const &context, random_state &random,
                    structure_weapon_world &world);
} // namespace earthsiege2

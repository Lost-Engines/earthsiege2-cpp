#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
namespace earthsiege2 {
enum class actor_pool {
  explosions,
  smoke_balls,
  smoke,
  fire,
  debris,
  meteors,
  projectiles,
  structures,
  hercs
};
struct mission_tick_state {
  bool frozen{false};
  bool step{false};
  bool playback{false};
  int16_t delta{81};
};
// Explicit subsystem boundaries preserve the original order while keeping host I/O outside the world.
class mission_tick_driver {
public:
  virtual ~mission_tick_driver() = default;
  virtual auto input()->int16_t = 0;
  virtual auto oldest(actor_pool pool)->std::optional<size_t> = 0;
  virtual auto newer(actor_pool pool, size_t object)->std::optional<size_t> = 0;
  virtual auto effect(actor_pool pool, size_t object)->bool = 0;
  virtual void defer_remove(actor_pool pool, size_t object) = 0;
  virtual auto groups() const->size_t = 0;
  virtual auto waiting(size_t group) const->bool = 0;
  virtual auto group_of(actor_pool pool, size_t object) const->size_t = 0;
  virtual void structure(size_t object) = 0;
  virtual void deploy(size_t group) = 0;
  virtual void orders(size_t group) = 0;
  virtual auto player_input(mission_tick_state &state)->bool = 0;
  virtual void action_timers() = 0;
  virtual void actions() = 0;
  virtual void view() = 0;
  virtual void detection() = 0;
  virtual void systems(size_t object) = 0;
  virtual auto player() const->size_t = 0;
  virtual auto dead(size_t object) const->bool = 0;
  virtual auto status()->int = 0;
  virtual void outnumbered_damage() = 0;
  virtual auto death_camera()->bool = 0;
  virtual auto alert(int status)->int = 0;                                     // modal result, including panel destruction
};
auto run_mission_tick(mission_tick_state &state, mission_tick_driver &driver)->bool;
} // namespace earthsiege2

#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
namespace earthsiege2 {
enum class behaviour_family : uint8_t {
  herc,
  aircraft
};
enum class herc_state : int16_t {
  deciding,
  player,
  player_fly,
  attacking,
  flanking,
  facing_off,
  attacking_base,
  attacking_flyer,
  patrolling,
  travelling,
  following,
  bulldog_travel,
  search_destroy,
  sleeping,
  skirting,
  guarding,
  driving_off,
  ramming,
  fleeing,
  in_limbo,
  dead,
  disabled
};
enum class aircraft_state : int16_t {
  deciding,
  attacking,
  patrolling,
  search_destroy,
  sleeping,
  scouting,
  dead
};
struct behaviour_descriptor {
  std::string_view name;
  int32_t dwell{0};
  uint16_t mask{0};
  int16_t comm{0};
  bool think{false};
  bool move{false};
  bool reassess{false};
};
auto descriptor(behaviour_family family, int16_t index)->behaviour_descriptor const &;
struct behaviour {
  behaviour_family family{};
  int16_t index{-1};
  uint8_t retained{0};
  int32_t countdown{0};
  int32_t elapsed{0};
  std::array<uint8_t, 40> scratch{};
  bool counted{false};
  bool first{false};
  std::array<uint8_t, 14> tail{};
  void install(behaviour_family kind, int16_t state, uint16_t &jitter);
  void count_tick();
};
class behaviour_driver {
public:
  virtual ~behaviour_driver() = default;
  virtual void reassess(behaviour &state) = 0;
  virtual void move(behaviour &state) = 0;
  virtual auto think(behaviour &state)->bool = 0;
};
void tick_behaviour(behaviour &state, bool &suppress_think, int16_t delta, behaviour_driver &driver);
// An ordered attack is handled by the combat selector rather than this mapping.
auto initial_herc_state(bool player, bool flyer, bool player_led, int16_t standing, int16_t order,
                        int16_t turret_limit)->std::optional<herc_state>;
auto initial_aircraft_state(int16_t order, bool &out_of_fight)->std::optional<aircraft_state>;
} // namespace earthsiege2

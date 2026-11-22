#pragma once
#include "resources/projectiles.h"
#include "simulation/model_math.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
struct projectile_ray {
  model_transform frame;
  int32_t length{0};
  int16_t slack{0};
  int16_t armour{0};
  int16_t shield{0};
  int16_t splash{0};
  std::array<int16_t, 12> effects{};
  int owner{0};
  int16_t shot_type{0};
  int16_t stashed_armour{0};                                                   // Plasma preserves this for structure-volume hits.
};
class projectile_world {
public:
  virtual ~projectile_world() = default;
  virtual auto hit(projectile_ray const &ray)->bool = 0;
  virtual void blast(vec3<int32_t> const &position, int32_t radius, int16_t damage, int owner,
                     int excluded) = 0;
  virtual void sound(int id, vec3<int32_t> const &position) = 0;
  virtual void beep(int id) = 0;
};
struct travelling_shot {
  int16_t subtype{0};
  int16_t projectile{-1};
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
  int16_t speed{0};
  int16_t age{0};
  int16_t timer{0};
  int target{-1};
  int owner{0};
  std::vector<int16_t> cells;
};
struct bullet_state : travelling_shot {
  int16_t power{0};
  int16_t factor{1024};
  int16_t rate{0};
};
struct projectile_target {
  vec3<int32_t> origin{};
  vec3<int32_t> aim{};
};
auto aim_angles(vec3<int32_t> const &position, vec3<int32_t> const &target)->vec3<int16_t>;
auto spawn_bullet(int16_t subtype, vec3<int32_t> position, vec3<int16_t> angles, std::optional<int16_t> power,
                  int16_t owner_speed, bool flyer, int target, int owner, bullet_type const &type,
                  std::span<projectile_type const> projectiles, std::span<int16_t const> cell_counts,
                  random_state &random, projectile_world &world)->bullet_state;
auto tick_bullet(bullet_state &state, bullet_type const &type, projectile_type const &projectile,
                 std::span<int16_t const> cell_counts, int16_t delta, int difficulty, int side,
                 projectile_target const &target, projectile_world &world)->bool;
struct rocket_state : travelling_shot {
  int16_t component{-1};
  int16_t beep{0};
  bool tracked{false};
  bool strike{false};
  bool owner_eo{false};
  std::array<uint8_t, 2> latched{};
};
struct rocket_component {
  bool alive{false};
  vec3<int32_t> position{};
};
auto nearest_rocket_component(vec3<int32_t> const &position, vec3<int16_t> const &angles,
                              std::span<rocket_component const> components)->int16_t;
// Recycled fields are supplied explicitly: the original leaves these bytes untouched.
auto spawn_rocket(int16_t subtype, vec3<int32_t> position, vec3<int16_t> angles, int16_t owner_speed,
                  bool player, bool lock, int target, int owner_kind, int owner, rocket_type const &type,
                  std::span<projectile_type const> projectiles, std::span<int16_t const> cell_counts,
                  int16_t component, std::array<int16_t, 3> recycled, projectile_world &world)
->rocket_state;
struct rocket_context {
  bool player{false};
  int selected{-1};
  bool emitting{false};
  bool jamming{false};
  bool spoof{false};
  vec3<int32_t> aim{};
  vec3<int32_t> camera{};
};
struct rocket_input {
  bool held{false};
  bool driving{false};
  vec2<int16_t> axes{};
};
auto tick_rocket(rocket_state &state, rocket_type const &type, projectile_type const &projectile,
                 std::span<int16_t const> cell_counts, int16_t delta, rocket_context const &context,
                 rocket_input &input, projectile_world &world)->bool;
} // namespace earthsiege2

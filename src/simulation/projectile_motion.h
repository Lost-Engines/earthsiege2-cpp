#pragma once
#include "resources/projectiles.h"
#include "simulation/model_math.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
struct projectile_ray {
  model_transform frame;
  int32_t length{};
  int16_t slack{}, armour{}, shield{}, splash{};
  std::array<int16_t, 12> effects{};
  int owner{};
  int16_t shot_type{};
  int16_t stashed_armour{};                                                    // Plasma preserves this for structure-volume hits.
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
  int16_t subtype{}, projectile{-1};
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
  int16_t speed{}, age{}, timer{};
  int target{-1}, owner{};
  std::vector<int16_t> cells;
};
struct bullet_state : travelling_shot {
  int16_t power{}, factor{1024}, rate{};
};
struct projectile_target {
  vec3<int32_t> origin{}, aim{};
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
  int16_t component{-1}, beep{};
  bool tracked{}, strike{}, owner_eo{};
  std::array<uint8_t, 2> latched{};
};
struct rocket_component {
  bool alive{};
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
  bool player{};
  int selected{-1};
  bool emitting{}, jamming{}, spoof{};
  vec3<int32_t> aim{}, camera{};
};
struct rocket_input {
  bool held{}, driving{};
  vec2<int16_t> axes{};
};
auto tick_rocket(rocket_state &state, rocket_type const &type, projectile_type const &projectile,
                 std::span<int16_t const> cell_counts, int16_t delta, rocket_context const &context,
                 rocket_input &input, projectile_world &world)->bool;
} // namespace earthsiege2

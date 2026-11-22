#pragma once
#include "simulation/collision_geometry.h"
#include "simulation/projectile_motion.h"
namespace earthsiege2 {
enum class impact_kind {
  building,
  flyer
};
struct object_impact_state {
  vec3<int32_t> position{};
  int32_t body_radius{0};
  int32_t shape_radius{0};
  int16_t hulk{-1};
  int16_t stages{0};
  int16_t stash{0};
  bool dead{false};
  bool invulnerable{false};
  bool spheres{true};
  bool spectator{false};
};
class object_impact_world {
public:
  virtual ~object_impact_world() = default;
  virtual auto component_position(size_t index)->vec3<int32_t> = 0;
  virtual void damage(int16_t index, int16_t amount, int attacker) = 0;
  virtual auto collision(projectile_ray const &ray)->std::optional<component_hit> = 0;
  virtual auto volume(projectile_ray const &ray)->std::optional<int32_t> = 0;
  virtual auto effect_available()->bool = 0;
  virtual void effect(int16_t id, vec3<int32_t> const &position, bool attached) = 0;
  virtual void debris(int group, vec3<int32_t> const &position) = 0;
};
void blast_object(object_impact_state &state, impact_kind kind, std::span<int16_t const> active,
                  int16_t damage, vec3<int32_t> const &centre, int16_t radius, int attacker,
                  random_state &random, object_impact_world &world);
auto hit_object(object_impact_state &state, impact_kind kind, projectile_ray &ray, random_state &random,
                object_impact_world &world)->int32_t;
} // namespace earthsiege2

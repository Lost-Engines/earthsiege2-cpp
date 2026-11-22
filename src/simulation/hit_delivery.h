#pragma once
#include "simulation/projectile_motion.h"
#include "simulation/targeting.h"
namespace earthsiege2 {
struct hit_body : combatant {
  bool waiting{false};
  bool action{false};
  bool action_blocked{false};
  int32_t radius{0};
};
class hit_world {
public:
  virtual ~hit_world() = default;
  virtual auto terrain(projectile_ray const &ray)->std::optional<int32_t> = 0;
  virtual auto receive(hit_body &body, projectile_ray const &ray, model_transform const &inverse)
->int32_t = 0;
  virtual void engage(int id) = 0;
  virtual void friendly_warning(int id) = 0;
  virtual void taking_fire(int id, int owner, int16_t damage) = 0;
  virtual auto effect_available()->bool = 0;
  virtual void effect(int16_t id, vec3<int32_t> const &position, int owner) = 0;
  // -2 identifies the ground intersection; other values are actor ids.
  virtual void blocked(int owner, int obstacle) = 0;
  virtual void blast_damage(int id, int16_t damage, vec3<int32_t> const &centre, int16_t radius,
                            int owner) = 0;
};
struct sweep_result {
  int32_t distance{0};
  model_transform inverse;
  bool engaged{false};
};
// Walks pool order and shortens the ray after each accepted hit. Earlier hits
// have already received damage, even when a later object is closer.
auto deliver_shot(std::span<hit_body> bodies, projectile_ray &ray, int excluded, int difficulty,
                  int warning_wingman, random_state &random, hit_world &world)->sweep_result;
auto deliver_blast(std::span<hit_body const> bodies, vec3<int32_t> const &centre, int32_t radius,
                   int16_t damage, int owner, int excluded, hit_world &world)->bool;
} // namespace earthsiege2

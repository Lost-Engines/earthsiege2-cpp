#pragma once
#include "simulation/collision_geometry.h"
#include "simulation/herc_health.h"
#include "simulation/projectile_motion.h"
namespace earthsiege2 {
struct herc_impact_state {
  int16_t silence{0};
  bool shields_down{false};
  bool rating_valid{false};
  int32_t damage_total{0};
};
struct herc_impact_context {
  vec3<int16_t> angles{};
  int16_t height{0};
  int16_t radius{0};
  bool player{false};
  bool destructible_mounts{false};
  int side{0};
};
class herc_impact_world {
public:
  virtual ~herc_impact_world() = default;
  virtual auto component_position(size_t index)->vec3<int32_t> = 0;
  virtual void damage(size_t index, int16_t amount, int attacker) = 0;
  virtual auto collision(projectile_ray const &ray)->std::optional<component_hit> = 0;
  virtual auto effect_available()->bool = 0;
  virtual void effect(int16_t id, vec3<int32_t> const &position) = 0;
  virtual void message(int id) = 0;
  virtual void shake() = 0;
  virtual void debris(int group, vec3<int32_t> const &position) = 0;
  virtual void destroy_mount(size_t) {}
  virtual void recover_mount(size_t, int16_t) {}
};
auto intersect_shield(shield_state &shield, model_transform const &object_in_ray, int32_t length,
                      int16_t height, int16_t radius, int16_t &incoming)->int32_t;
void blast_herc(herc_health_state &health, herc_impact_context const &context, int16_t damage,
                vec3<int32_t> const &centre, int16_t radius, int attacker, random_state &random,
                herc_impact_world &world);
void direct_herc_damage(herc_health_state &health, damage_table const &table,
                        herc_impact_context const &context, size_t component, vec3<int32_t> const &position,
                        projectile_ray const &ray, random_state &random, herc_impact_world &world);
auto hit_herc(herc_health_state &health, damage_table const &table, herc_impact_state &state,
              herc_impact_context const &context, projectile_ray const &ray, random_state &random,
              herc_impact_world &world)->int32_t;
} // namespace earthsiege2

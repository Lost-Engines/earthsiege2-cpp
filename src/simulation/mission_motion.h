#pragma once
#include <functional>
#include <memory>
#include "simulation/footsteps.h"
#include "simulation/mission_scene.h"
#include "simulation/model_rig.h"
#include "simulation/walk_contacts.h"
#include "simulation/walking_actor.h"
namespace earthsiege2 {
class motion_effects {
public:
  virtual ~motion_effects() = default;
  virtual void bump(size_t actor) = 0;
  virtual void blast(size_t actor, int16_t damage, vec3<int32_t> const &centre, int16_t radius,
                     int owner) = 0;
  virtual void damage(size_t actor, int16_t component, int16_t amount) = 0;
  virtual void spread_damage(size_t actor, int16_t maximum, int16_t odds) = 0;
  virtual void local_sound(size_t actor, int id) = 0;
  virtual void sound(size_t actor, int id, vec3<int32_t> const &position) = 0;
  virtual void shake(size_t actor, int value) = 0;
  virtual void step_kick(size_t actor) = 0;
};
// Movement and physical contacts for the scene's walkers. The mission driver
// calls move before AI/control and calls the player's pilot pass after groups.
class mission_motion {
  struct body;
  struct callbacks;
  mission_scene &scene;
  std::vector<model_rig> rigs;
  std::vector<structure_type> structures;
  std::vector<std::unique_ptr<body>> bodies;
  std::vector<size_t> order;
  std::vector<vec2<int32_t>> firing_line_;
  motion_effects &effects;
  std::optional<size_t> player_id;
  vec3<int32_t> camera_position{};
  void sync(size_t id);
  auto contacts() const->std::vector<contact_body>;
  auto volume(size_t id, bool movement) const->collision_heightfield const *;

public:
  void firing_line(std::vector<vec2<int32_t>> points) {
    firing_line_ = std::move(points);
  }
  auto firing_line() const->std::span<vec2<int32_t> const> {
    return firing_line_;
  }
  void bind_animation(size_t actor, std::function<void(model_instance &)> animate);
  mission_motion(resource_store const &resources, mission_scene &scene, std::span<model_rig const> rigs,
                 motion_effects &effects);
  ~mission_motion();
  mission_motion(mission_motion const &) = delete;
  auto operator=(mission_motion const &)->mission_motion & = delete;
  auto player() const->std::optional<size_t> {
    return player_id;
  }
  auto walker(size_t id)->walking_actor *;
  auto walker(size_t id) const->walking_actor const *;
  void place(size_t actor, vec3<int32_t> const &position, std::optional<int16_t> heading = {});
  void replace_rig(size_t id, model_rig rig);
  auto feet(size_t id)->footstep_state &;
  void camera(vec3<int32_t> const &position) {
    camera_position = position;
  }
  auto blocked_by_structure(vec3<int32_t> const &point, int excluded = -1) const->bool;
  auto vehicle_blocked(size_t actor)->bool;
  auto shape_hit(vec3<int32_t> const &start, vec3<int32_t> const &end) const
->std::optional<std::pair<size_t, int32_t>>;
  auto shape_ray(vec3<int32_t> const &start, vec3<int32_t> const &end) const->std::optional<int32_t>;
  auto ram_move(size_t id, int16_t delta, unsigned int difficulty = 1)->bool;
  void move(size_t id, int16_t delta, unsigned int difficulty = 1);
  auto drive(size_t id, int16_t turn, int16_t desired, int16_t delta, gait_context context,
             bool ignore_obstacles = false)->gait_context;
  auto pilot(size_t id, int16_t turn, int16_t axis, int16_t delta, gait_context context,
             bool incremental = true, int16_t direction = 0)->gait_context;
};
} // namespace earthsiege2

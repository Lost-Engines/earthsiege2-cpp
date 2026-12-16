#pragma once
#include "simulation/herc_combat.h"
#include "simulation/mission_motion.h"
#include "simulation/torso.h"
namespace earthsiege2 {
struct pilot_controls {
  int16_t turn{0};
  int16_t throttle{0};
  int16_t twist{0};
  int16_t pitch{0};
  bool fire{false};
  bool centre{false};
  bool stop{false};
  bool camera{false};
};
// The walking pilot's input pass, after the mission's movement pass. World
// scheduling and hit/effect delivery remain owned by the mission driver.
class mission_pilot {
  mission_scene &scene;
  mission_motion &motion;
  model_rig rig;
  size_t actor;
  torso_controller torso;
  herc_combat &combat;
  bool centring{false};
  bool body_centring{false};
  int16_t body_heading{0};
  std::optional<vec3<int32_t>> target_point;
  int target_range{0};
  bool tracking_enabled{false};
  int16_t track_idle{0};

public:
  int16_t throttle_mode{0};
  mission_pilot(mission_scene &scene, mission_motion &motion, size_t actor, model_rig const &rig,
                herc_combat &combat);
  auto input(pilot_controls const &controls, int16_t delta, bool unlimited = false)->trigger_result;
  auto body() const->model_transform;
  auto camera_node() const->model_transform;
  auto eye() const->model_transform;
  auto turret() const->torso_state const & {
    return torso.state;
  }
  void converge(int32_t range);
  void centre_body();
  void update_tracking(bool target_changed, bool selected, int16_t delta);
  void target(std::optional<vec3<int32_t>> point, int range);
};
} // namespace earthsiege2

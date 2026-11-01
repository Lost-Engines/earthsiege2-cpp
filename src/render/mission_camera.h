#pragma once
#include "simulation/mission_runtime.h"
#include "simulation/view_camera.h"
#include <map>
namespace earthsiege2 {
// View-chain state and per-squadmate CAM instances, sharing one chase history.
class mission_camera {
  mission_scene &scene;
  mission_runtime &world;
  std::map<size_t, view_camera> cameras;
  camera_trail trail;
  size_t chosen, viewed_;
  int mode_{2};
  bool preferred{true}, dying{}, flyer{};
  unsigned frames{};
  auto pose(size_t actor) const -> camera_pose;
  auto select(size_t actor) -> view_camera &;

public:
  mission_camera(mission_scene &scene, mission_runtime &world);
  auto mode() const -> int {
    return mode_;
  }
  auto external() const -> bool {
    return mode_ != 2;
  }
  auto viewed() const -> size_t {
    return viewed_;
  }
  auto camera_control() const -> bool;
  auto locked() const -> bool {
    return dying;
  }
  auto current() const -> view_camera const &;
  void enter();
  void leave();
  void toggle_control();
  void next();
  void free();
  void chase();
  void death(bool flyer);
  void input(pilot_controls &controls, bool throttle_present = false);
  void tick(int16_t delta);
  auto preferences_camera() const -> view_camera;
  void preview_tick(view_camera &camera, int16_t delta = 81);
};
} // namespace earthsiege2

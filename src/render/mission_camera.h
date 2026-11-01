#pragma once
#include "simulation/mission_runtime.h"
#include "simulation/view_chain.h"
namespace earthsiege2 {
class mission_camera {
  mission_scene &scene;
  mission_runtime &world;
  view_chain chain;
  camera_trail trail;
  bool dying{}, flyer{};
  unsigned frames{};
  auto pose(size_t actor) const -> camera_pose;
  auto subject(size_t actor) const -> camera_subject;
  auto subjects() const -> std::vector<camera_subject>;
  void sync_attached();

public:
  mission_camera(mission_scene &scene, mission_runtime &world);
  auto mode() const -> int {
    return chain.mode;
  }
  auto external() const -> bool {
    return chain.mode != 2;
  }
  auto viewed() const -> size_t {
    return size_t(chain.viewed);
  }
  auto camera_control() const -> bool {
    return chain.control;
  }
  auto locked() const -> bool {
    return chain.current().locked;
  }
  auto current() const -> view_camera const & {
    return chain.current();
  }
  auto caption_actor() const -> int {
    return chain.caption_subject;
  }
  auto caption_controls_camera() const -> bool {
    return chain.caption_control;
  }
  auto attached_view() const -> model_transform;
  auto command(int key, bool developer = false) -> int;
  auto request_chase() -> int;
  void apply_transition();
  void frame_presented() {
    ++frames;
  }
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

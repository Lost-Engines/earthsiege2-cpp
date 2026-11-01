#include "mission_camera.h"
#include <algorithm>
namespace earthsiege2 {
mission_camera::mission_camera(mission_scene &s, mission_runtime &w)
    : scene{s}, world{w}, chosen{w.player()}, viewed_{w.player()} {
  trail.prime(pose(w.player()));
  select(w.player()).mode = 2;
}
auto mission_camera::pose(size_t id) const -> camera_pose {
  auto const &a = scene.actors.at(id);
  return {a.position, {a.pitch, a.roll, a.heading}};
}
auto mission_camera::select(size_t id) -> view_camera & {
  auto [it, created] = cameras.try_emplace(id);
  auto &c = it->second;
  if(created) {
    auto h = world.combat().herc(id);
    c.attach(h ? vec3<int16_t>{0, h->profile().field(102), h->profile().field(104)} : vec3<int16_t>{});
    // Attach resets the orbit fields but preserves the previous view pose.
    // Ground rollback on the first orbit frame reads that saved pitch.
    static_cast<camera_pose &>(c) =
        external() ? static_cast<camera_pose const &>(cameras.at(viewed_))
                   : camera_pose{world.camera().translation, transform_angles(world.camera())};
  }
  viewed_ = id;
  c.mode = 1;
  return c;
}
auto mission_camera::current() const -> view_camera const & {
  return cameras.at(viewed_);
}
auto mission_camera::camera_control() const -> bool {
  if(dying)
    return true;
  if(mode_ == 1)
    return preferred;
  return mode_ == 3 && (viewed_ != world.player() || preferred);
}
void mission_camera::enter() {
  if(!dying) {
    select(chosen);
    mode_ = 3;
  }
}
void mission_camera::leave() {
  if(!dying) {
    mode_ = 2;
    viewed_ = world.player();
    cameras.at(viewed_).mode = 2;
  }
}
void mission_camera::toggle_control() {
  if(!dying)
    preferred = !preferred;
}
void mission_camera::next() {
  if(dying || mode_ != 3)
    return;
  auto units = world.combat().ordered_units();
  auto at = std::ranges::find_if(units, [&](auto const &u) { return u.id == viewed_; });
  size_t first = size_t(at - units.begin());
  for(size_t i = 1; i <= units.size(); ++i) {
    auto const &u = units[(first + i) % units.size()];
    if(scene.actors[u.id].group == scene.actors[world.player()].group && u.position[2] >= 0) {
      chosen = u.id;
      select(chosen);
      break;
    }
  }
}
void mission_camera::free() {
  if(!dying && mode_ == 3) {
    mode_ = 1;
    cameras.at(viewed_).mode = 0;
  }
}
void mission_camera::chase() {
  if(dying || frames <= 49)
    return;
  if(mode_ == 2) {
    select(world.player());
    cameras.at(viewed_).mode = 3;
    mode_ = 4;
  } else if(mode_ != 3)
    leave(); // Retail's pending chase from orbit is never applied.
}
void mission_camera::death(bool air) {
  if(dying)
    return;
  flyer = air;
  chosen = world.player();
  auto &c = select(chosen);
  mode_ = 3;
  c.orbit = {int16_t(air ? -8000 : 8000), 0, 0};
  c.distance = air ? 7000 : 2500;
  c.locked = true;
  dying = true;
}
void mission_camera::input(pilot_controls &controls, bool throttle_present) {
  auto &c = cameras.at(viewed_);
  bool camera = camera_control();
  c.steer(camera ? controls.turn : 0, camera ? controls.throttle : 0, camera && controls.fire);
  if(camera) {
    auto pitch = controls.pitch;
    controls = {};
    if(throttle_present)
      controls.pitch = pitch;
  }
}
auto mission_camera::preferences_camera() const -> view_camera {
  auto c = current();
  auto h = world.combat().herc(world.player());
  c.attach(h ? vec3<int16_t>{0, h->profile().field(102), h->profile().field(104)} : vec3<int16_t>{});
  return c;
}
void mission_camera::preview_tick(view_camera &camera, int16_t delta) {
  trail.record(pose(world.player()), delta);
  camera.steer(-64, 0, false);
  camera.update(
      pose(world.player()), trail, [&](auto p) { return scene.ground.height_at(p[0], p[1]); },
      [&](auto p) { return scene.ground.normal_at(p[0], p[1]); });
}
void mission_camera::tick(int16_t delta) {
  trail.record(pose(world.player()), delta);
  ++frames;
  if(!external())
    return;
  auto &c = cameras.at(viewed_);
  if(dying) {
    c.locked = false;
    c.steer(50, flyer ? 30 : -30, flyer);
    c.locked = true;
  }
  c.update(
      pose(viewed_), trail, [&](auto p) { return scene.ground.height_at(p[0], p[1]); },
      [&](auto p) { return scene.ground.normal_at(p[0], p[1]); });
}
} // namespace earthsiege2

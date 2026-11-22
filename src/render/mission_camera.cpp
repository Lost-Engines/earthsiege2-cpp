#include "mission_camera.h"
namespace earthsiege2 {
mission_camera::mission_camera(mission_scene &s, mission_runtime &w)
    : scene{s}, world{w},
      chain{int(w.player()), s.groups.at(s.actors.at(w.player()).group).actors.size(), subject(w.player())} {
  trail.prime(pose(w.player()));
  sync_attached();
}
auto mission_camera::pose(size_t id) const->camera_pose {
  auto const &a = scene.actors.at(id);
  return {a.position, {a.pitch, a.roll, a.heading}};
}
auto mission_camera::subject(size_t id) const->camera_subject {
  auto const &a = scene.actors.at(id);
  camera_subject s{int(id), int(a.group), a.position[2]};
  if(auto h = world.combat().herc(id)) {
    s.eye = {0, h->profile().field(98), h->profile().field(100)};
    s.centre = {0, h->profile().field(102), h->profile().field(104)};
  } else if(a.kind == actor_kind::structure) {
    s.centre[2] = int16_t(world.combat().unit(id).sight_height);
  }
  return s;
}
auto mission_camera::subjects() const->std::vector<camera_subject> {
  std::vector<camera_subject> result;
  for(auto const &u : world.combat().ordered_units()) {
    result.push_back(subject(u.id));
  }
  return result;
}
auto mission_camera::attached_view() const->model_transform {
  auto id = viewed();
  if(id == world.player()) {
    return world.camera();
  }
  auto frame = world.combat().world(id);
  if(auto h = world.combat().herc(id)) {
    auto const &rig = world.combat().model(id);
    auto node = model_part_node(*rig.root, h->profile().field(10));
    if(node >= 0) {
      frame = compose_transforms(rig.pose->transforms().at(node), frame);
    }
    frame.translation = transform_point(vector_cast<int32_t>(chain.current().eye), frame);
  } else if(scene.actors[id].kind == actor_kind::structure) {
    frame.translation = transform_point({0, 0, world.combat().unit(id).sight_height}, frame);
  }
  return frame;
}
void mission_camera::sync_attached() {
  if(chain.mode != 2) {
    return;
  }
  auto frame = attached_view();
  static_cast<camera_pose &>(chain.current()) = {frame.translation, transform_angles(frame)};
}
auto mission_camera::command(int key, bool developer)->int {
  sync_attached();
  auto list = subjects();
  // Tab/Enter changes the preferred owner now; ViewChain_Apply publishes it
  // after this tick's player input. Applying here redirects the current axes.
  return chain.command(key, developer, list);
}
void mission_camera::apply_transition() {
  auto list = subjects();
  chain.apply(true, list);
  sync_attached();
}
void mission_camera::enter() {
  if(locked()) {
    return;
  }
  sync_attached();
  chain.pending = 3;
  apply_transition();
}
void mission_camera::leave() {
  if(locked()) {
    return;
  }
  chain.pending = 2;
  apply_transition();
}
void mission_camera::toggle_control() {
  command(0x1c);
}
void mission_camera::next() {
  command(0x31);
}
void mission_camera::free() {
  command(0x421, true);
}
auto mission_camera::request_chase()->int {
  return chain.chase(frames);
}
void mission_camera::chase() {
  if(request_chase() >= 0) {
    apply_transition();
  }
}
void mission_camera::death(bool air) {
  if(dying) {
    return;
  }
  flyer = air;
  chain.chosen = int(world.player());
  auto list = subjects();
  chain.select(chain.chosen, list);
  chain.mode = chain.pending = 3;
  chain.control = true;
  chain.caption_frames = 2;
  auto &c = chain.current();
  c.orbit = {int16_t(air ? -8000 : 8000), 0, 0};
  c.distance = air ? 7000 : 2500;
  c.locked = true;
  dying = true;
}
void mission_camera::input(pilot_controls &controls, bool throttle_present) {
  auto &c = chain.current();
  bool camera = camera_control();
  c.steer(camera ? controls.turn : 0, camera ? controls.throttle : 0, camera && controls.fire);
  if(camera) {
    auto pitch = controls.pitch;
    controls = {};
    controls.camera = true;
    if(throttle_present) {
      controls.pitch = pitch;
    }
  }
}
auto mission_camera::preferences_camera() const->view_camera {
  auto c = current();
  auto s = subject(world.player());
  c.eye = s.eye;
  c.attach(s.centre);
  return c;
}
void mission_camera::preview_tick(view_camera &camera, int16_t delta) {
  trail.record(pose(world.player()), delta);
  camera.steer(-64, 0, false);
  camera.update(
      pose(world.player()), trail, [&](auto p){ return scene.ground.height_at(p[0], p[1]); },
      [&](auto p){ return scene.ground.normal_at(p[0], p[1]); });
}
void mission_camera::tick(int16_t delta) {
  trail.record(pose(world.player()), delta);
  auto list = subjects();
  chain.apply(false, list);
  sync_attached();
  if(!external()) {
    return;
  }
  auto &c = chain.current();
  if(dying) {
    c.locked = false;
    c.steer(50, flyer ? 30 : -30, flyer);
    c.locked = true;
  }
  c.update(
      pose(viewed()), trail, [&](auto p){ return scene.ground.height_at(p[0], p[1]); },
      [&](auto p){ return scene.ground.normal_at(p[0], p[1]); });
}
} // namespace earthsiege2

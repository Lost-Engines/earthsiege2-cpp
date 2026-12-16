#include "mission_pilot.h"
#include "simulation/fixed_math.h"
#include "simulation/projectile_motion.h"
namespace earthsiege2 {
mission_pilot::mission_pilot(mission_scene &s, mission_motion &m, size_t a, model_rig const &r,
                             herc_combat &c)
    : scene{s},
      motion{m},
      rig{r},
      actor{a},
      torso{r},
      combat{c} {
  // Input seeks the parked channels; the next movement pass evaluates them.
  motion.bind_animation(actor, [this](model_instance &pose){torso.pose(pose);});
}
auto mission_pilot::body() const->model_transform {
  auto const &a{scene.actors.at(actor)};
  auto frame = rotation_transform({a.pitch, a.roll, a.heading});
  frame.translation = a.position;
  return frame;
}
auto mission_pilot::camera_node() const->model_transform {
  auto node = model_part_node(*rig.root, rig.profile->field(10));
  return node >= 0 ? compose_transforms(rig.pose->transforms().at(node), body()) : body();
}
auto mission_pilot::eye() const->model_transform {
  auto frame = camera_node();
  frame.translation = transform_point({0, rig.profile->field(98), rig.profile->field(100)}, frame);
  return frame;
}
void mission_pilot::converge(int32_t range) {
  combat.converge(range);
}
void mission_pilot::target(std::optional<vec3<int32_t>> point, int range) {
  target_point = point;
  target_range = range;
}
void mission_pilot::update_tracking(bool target_changed, bool selected, int16_t delta) {
  // T changes the cockpit switch. Enabling reaches the pilot after input
  // (410bcd -> 410f04), while switching off takes effect at once (4605e2).
  tracking_enabled = combat.auto_track;
  // Expiry requests centring on the next input, even while the pilot is
  // twisting manually; a selected but destroyed target does not arm it.
  if(tracking_enabled && !selected) {
    if(target_changed) {
      track_idle = 4500;
    }
    if(!(track_idle = countdown(track_idle, delta))) {
      centring = true;
    }
  }
}
void mission_pilot::centre_body() {
  body_heading = wrap_word(int(scene.actors[actor].heading) - torso.state.twist);
  body_centring = true;
  centring = false;
}
auto mission_pilot::input(pilot_controls const &controls, int16_t delta, bool unlimited)->trigger_result {
  auto walker = motion.walker(actor);
  if(!walker) {
    throw std::runtime_error{"walking pilot requires walking chassis"};
  }
  if(controls.stop) {
    walker->state().throttle = 0;
  }
  if(controls.centre) {
    centring = true;
    body_centring = false;
    combat.auto_track = false;
  }
  bool centring_body = body_centring;
  auto turn = controls.turn;
  auto twist = controls.twist;
  if(centring_body) {
    auto command = centre_body_axes(scene.actors[actor].heading, torso.state.twist, body_heading,
                                    wrap_word(world_travel_speed(walker->state().speed, false)));
    turn = command.steering;
    twist = command.twist;
    body_centring = !command.finished;
  }
  auto &h{combat.health};
  gait_context c;
  c.player = true;
  c.immobile = h.immobile;
  c.legs_damaged = h.leg_damage;
  c.legs_crippled = h.structural;
  c.reactor_degraded = h.engine_damage;
  c.reactor_critical = h.engine_critical;
  c.collapsed = combat.collapsed;
  for(auto const &w : combat.weapons) {
    if(w.id == 31) {
      c.turbo_engaged = w.turbo_engaged;
      c.turbo_damage = w.cached_damage;
      break;
    }
  }
  c = motion.pilot(actor, turn, controls.throttle, delta, c, controls.camera || !throttle_mode,
                   throttle_mode);
  combat.collapsed = c.collapsed;
  combat.travel_speed = world_travel_speed(walker->state().speed, false);
  h.position = scene.actors[actor].position;
  if(controls.twist || controls.pitch) {
    centring = false;
  }
  bool tracked{false};
  if(!centring_body && !controls.twist && !controls.pitch && combat.auto_track && tracking_enabled) {
    if(target_point) {
      auto node = model_part_node(*rig.root, rig.profile->field(10));
      auto camera = node >= 0 ? rig.pose->transforms().at(node) : model_transform{};
      int range{0};
      torso.track(*target_point, body(), camera, rig.profile->field(100), delta, &range);
      converge(range);
      centring = false;
      tracked = true;
    }
  }
  if(centring && !centring_body) {
    torso.centre(delta);
  } else if(!tracked) {
    torso.twist(twist, delta);
    torso.pitch(controls.pitch, delta);
  }
  if(!tracked) {
    converge(target_range);
  }
  return controls.camera ? trigger_result{} : combat.shoot(controls.fire, unlimited, int(actor), body());
}
} // namespace earthsiege2

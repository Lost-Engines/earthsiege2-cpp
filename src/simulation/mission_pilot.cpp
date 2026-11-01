#include "mission_pilot.h"
#include "simulation/fixed_math.h"
#include "simulation/projectile_motion.h"
namespace earthsiege2 {
mission_pilot::mission_pilot(mission_scene &s, mission_motion &m, size_t a, model_rig const &r,
                             herc_combat &c)
    : scene{s}, motion{m}, rig{r}, actor{a}, torso{r}, combat{c} {}
auto mission_pilot::body() const -> model_transform {
  auto const &a = scene.actors.at(actor);
  auto frame = rotation_transform({a.pitch, a.roll, a.heading});
  frame.translation = a.position;
  return frame;
}
auto mission_pilot::camera_node() const -> model_transform {
  auto node = model_part_node(*rig.root, rig.profile->field(10));
  return node >= 0 ? compose_transforms(rig.pose->transforms().at(node), body()) : body();
}
auto mission_pilot::eye() const -> model_transform {
  auto frame = camera_node();
  frame.translation = transform_point({0, rig.profile->field(98), rig.profile->field(100)}, frame);
  return frame;
}
void mission_pilot::converge(int32_t range) {
  combat.converge(range);
}
auto mission_pilot::input(pilot_controls const &controls, int16_t delta, bool unlimited) -> trigger_result {
  auto walker = motion.walker(actor);
  if(!walker)
    throw std::runtime_error{"walking pilot requires walking chassis"};
  if(controls.stop)
    walker->state().throttle = 0;
  auto &h = combat.health;
  gait_context c;
  c.player = true;
  c.immobile = h.immobile;
  c.legs_damaged = h.leg_damage;
  c.legs_crippled = h.structural;
  c.reactor_degraded = h.engine_damage;
  c.reactor_critical = h.engine_critical;
  c.collapsed = combat.collapsed;
  c = motion.pilot(actor, controls.turn, controls.throttle, delta, c);
  combat.collapsed = c.collapsed;
  combat.travel_speed = world_travel_speed(walker->state().speed, false);
  h.position = scene.actors[actor].position;
  if(controls.centre)
    centring = true;
  if(controls.twist || controls.pitch)
    centring = false;
  if(centring)
    torso.centre(delta);
  else {
    torso.twist(controls.twist, delta);
    torso.pitch(controls.pitch, delta);
  }
  torso.pose(*rig.pose);
  converge(0);
  return combat.shoot(controls.fire, unlimited, int(actor), body());
}
} // namespace earthsiege2

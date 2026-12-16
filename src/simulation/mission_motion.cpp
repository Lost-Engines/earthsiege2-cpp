#include "mission_motion.h"
#include <algorithm>
#include <numeric>
#include <tuple>
#include "simulation/avoidance.h"
#include "simulation/collision_geometry.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
#include "simulation/projectile_motion.h"
#include "simulation/structure_health.h"
namespace earthsiege2 {
struct mission_motion::body {
  std::unique_ptr<walking_actor> walking;
  footstep_state feet;
  std::function<void(model_instance &)> animate;
};
mission_motion::mission_motion(resource_store const &resources, mission_scene &s,
                               std::span<model_rig const> r, motion_effects &e)
    : scene{s},
      rigs{r.begin(), r.end()},
      structures{read_structure_types(resources.read("dat/bases.dat"))},
      effects{e} {
  if(rigs.size() != scene.actors.size()) {
    throw std::runtime_error{"movement rig count differs from scene"};
  }
  for(size_t id{0}; id < rigs.size(); ++id) {
    auto const &a{scene.actors[id]};
    auto const &rig{rigs[id]};
    if(!rig.root || !rig.pose) {
      throw std::runtime_error{"incomplete movement rig"};
    }
    auto b = std::make_unique<body>();
    bool player = a.kind == actor_kind::herc && a.group == 0 && a.slot == 0;
    if(player) {
      player_id = id;
    }
    if(a.kind == actor_kind::herc && rig.profile && !rig.profile->field(78)) {
      auto const &shape{std::get<shape_part>(rig.root->content)};
      if(!shape.animation) {
        throw std::runtime_error{"walking HERC has no animation"};
      }
      b->walking = std::make_unique<walking_actor>(*rig.profile, *shape.animation, a.position,
                                                   vec3<int16_t>{a.pitch, a.roll, a.heading}, player);
      // The five-byte array ends at the first negative entry.
      size_t shadows{0};
      while(shadows < 5 && rig.profile->raw[112 + shadows] < 128) {
        ++shadows;
      }
      b->feet.shadows.resize(shadows);
    }
    bodies.push_back(std::move(b));
  }
  order = mission_object_order(scene);
}
mission_motion::~mission_motion() = default;
void mission_motion::bind_animation(size_t actor, std::function<void(model_instance &)> animate) {
  bodies.at(actor)->animate = std::move(animate);
}
auto mission_motion::walker(size_t id)->walking_actor * {
  return bodies.at(id)->walking.get();
}
auto mission_motion::walker(size_t id) const->walking_actor const * {
  return bodies.at(id)->walking.get();
}
void mission_motion::place(size_t id, vec3<int32_t> const &position, std::optional<int16_t> heading) {
  auto &a{scene.actors.at(id)};
  a.position = position;
  if(heading) {
    a.heading = *heading;
  }
  if(auto w = walker(id)) {
    auto &s{w->state()};
    s.position = position;
    if(heading) {
      s.angles[2] = *heading;
      s.cached = false;
      w->controller().state().heading = *heading;
    }
  }
}
void mission_motion::replace_rig(size_t id, model_rig rig) {
  if(scene.actors.at(id).kind != actor_kind::structure || !rig.root || !rig.pose) {
    throw std::runtime_error{"only structure rigs can be replaced during a mission"};
  }
  rigs.at(id) = rig;
}
auto mission_motion::feet(size_t id)->footstep_state & {
  return bodies.at(id)->feet;
}
void mission_motion::sync(size_t id) {
  auto const &s{walker(id)->state()};
  auto &a{scene.actors.at(id)};
  a.position = s.position;
  a.pitch = s.angles[0];
  a.roll = s.angles[1];
  a.heading = s.angles[2];
}
auto mission_motion::contacts() const->std::vector<contact_body> {
  std::vector<contact_body> result;
  for(auto id : order) {
    auto const &a{scene.actors[id]};
    contact_body c;
    c.id = int(id);
    c.kind = a.kind == actor_kind::herc ? 0 : a.kind == actor_kind::structure ? 1 : 2;
    c.position = a.position;
    c.angles = {a.pitch, a.roll, a.heading};
    c.waiting = a.waiting;
    c.player = player_id == id;
    if(auto w = walker(id)) {
      c.position = w->state().position;
      c.angles = w->state().angles;
      c.speed = w->state().speed;
    }
    if(rigs[id].profile) {
      auto const &p{*rigs[id].profile};
      c.body_radius = c.collision_radius = p.field(110);
      c.mass = p.field(76);
      auto node = model_part_node(*rigs[id].root, p.field(10));
      if(node >= 0) {
        c.eye_height = wrap_word(rigs[id].pose->transforms().at(node).translation[2]);
      }
    } else if(a.kind == actor_kind::structure) {
      auto const &t{structures.at(a.type)};
      c.body_radius = t.hit_radius;
      c.collision_radius =
          structure_uses_collision_sphere(t, a.destroyed, a.destruction_stages) ? t.hit_radius : 0;
    }
    result.push_back(c);
  }
  return result;
}
auto mission_motion::volume(size_t id, bool movement) const->collision_heightfield const * {
  auto const &a{scene.actors[id]};
  if(a.kind != actor_kind::structure) {
    return nullptr;
  }
  auto const &t{structures.at(a.type)};
  // Movement drops single-part structures without a hulk as soon as they die.
  // AI rays retain that volume until the destruction sequence hides the model.
  if(movement ? !structure_uses_collision_volume(t, a.destroyed, a.destruction_stages)
              : structure_uses_collision_sphere(t, a.destroyed, a.destruction_stages)) {
    return nullptr;
  }
  auto const &shape{std::get<shape_part>(rigs[id].root->content)};
  return shape.collision && !shape.collision->cells.empty() ? &*shape.collision : nullptr;
}
auto mission_motion::blocked_by_structure(vec3<int32_t> const &point, int excluded) const->bool {
  // This pass intentionally includes structures awaiting deployment, as retail does.
  for(auto id : order) {
    if(auto grid = int(id) == excluded ? nullptr : volume(id, true)) {
      auto const &a{scene.actors[id]};
      vec3<int32_t> relative{wrap_long(int64_t(point[0]) - a.position[0]),
                             wrap_long(int64_t(point[1]) - a.position[1]), 0};
      if(fast_distance_2d(relative[0], relative[1]) >= rigs[id].root->header.radius) {
        continue;
      }
      auto frame = rotation_transform({a.pitch, a.roll, a.heading});
      frame.basis[4] = frame.basis[5] = frame.basis[6] = frame.basis[7] = 0;
      frame.type = 1;
      relative = rotate_vector(relative, inverse_transform(frame));
      if(grid_height(*grid, relative, 0)) {
        return true;
      }
    }
  }
  return false;
}
auto mission_motion::vehicle_blocked(size_t id)->bool {
  auto objects = contacts();
  auto self = std::ranges::find(objects, int(id), &contact_body::id);
  return vehicle_contact(
      *self, objects, [&](int other){effects.bump(other);},
      [&](vec3<int32_t> const &p, int16_t){return blocked_by_structure(p, int(id));});
}
auto mission_motion::shape_hit(vec3<int32_t> const &start, vec3<int32_t> const &end) const
->std::optional<std::pair<size_t, int32_t>> {
  std::optional<std::pair<size_t, int32_t>> nearest;
  auto ray = rotation_transform(aim_angles(start, end));
  ray.translation = start;
  vec3<int32_t> delta{};
  for(size_t i{0}; i < 3; ++i) {
    delta[i] = wrap_long(int64_t(end[i]) - start[i]);
  }
  auto length = fast_distance(delta);
  // Retail rebuilds the endpoint from the quantised angle and approximate
  // length, then shortens that ray after each structure hit.
  for(auto id : order) {
    if(auto grid = volume(id, false)) {
      auto const &a{scene.actors[id]};
      auto frame = rotation_transform({a.pitch, a.roll, a.heading});
      frame.translation = a.position;
      if(auto hit = grid_ray_distance(*grid, frame, rigs[id].root->header.radius, ray, length, 0)) {
        length = *hit;
        nearest = std::pair{id, length};
        if(length < 500) {
          break;
        }
      }
    }
  }
  return nearest;
}
auto mission_motion::shape_ray(vec3<int32_t> const &start, vec3<int32_t> const &end) const
->std::optional<int32_t> {
  auto hit = shape_hit(start, end);
  return hit ? std::optional{hit->second} : std::nullopt;
}
struct mission_motion::callbacks : walking_contacts,
                                   walk_contact_world,
                                   footstep_effects,
                                   gait_effects,
                                   avoidance_world {
  mission_motion &m;
  size_t id;
  unsigned int difficulty{0};
  std::span<vec2<int32_t> const> firing_line;
  callbacks(mission_motion &m, size_t id)
    : m{m},
      id{id} {}
  auto height(vec3<int32_t> const &p)->int32_t override {
    return m.scene.ground.height_at(p[0], p[1]);
  }
  auto normal(vec3<int32_t> const &p)->std::optional<vec3<int16_t>> override {
    return m.scene.ground.normal_at(p[0], p[1]);
  }
  auto volume(vec3<int32_t> const &p, int16_t)->bool override {
    return m.blocked_by_structure(p);
  }
  auto shape(vec3<int32_t> const &a, vec3<int32_t> const &b)->std::optional<int32_t> override {
    return m.shape_ray(a, b);
  }
  auto terrain(vec3<int32_t> const &a, vec3<int32_t> const &b)->std::optional<vec3<int32_t>> override {
    return m.scene.ground.ray(a, b, true);
  }
  void bump(int who) override {
    m.effects.bump(who);
  }
  void blast(int who, int16_t damage, vec3<int32_t> const &p, int16_t radius, int owner) override {
    m.effects.blast(who, damage, p, radius, owner);
  }
  void component(int who, int16_t part, int16_t amount) override {
    m.effects.damage(who, part, amount);
  }
  void shake(int value) override {
    m.effects.shake(id, value);
  }
  // Wall and slide impacts call Sound_Play directly (0x41a4ab, 0x4195ab).
  // A collapsing walker uses the same sample with a world position instead.
  void local_sound(int value) override {
    m.effects.local_sound(id, value);
  }
  void sound(int value) override {
    sound(value, m.walker(id)->state().position);
  }
  void sound(int value, vec3<int32_t> const &p) override {
    m.effects.sound(id, value, p);
  }
  void kick() override {
    m.effects.step_kick(id);
  }
  auto blocked(walking_state &s, model_instance const &)->bool override {
    // Retail applies the trial step to the actor before contact damage. The
    // caller publishes the final position again after any blocked-step rollback.
    m.sync(id);
    auto objects = m.contacts();
    auto self = std::ranges::find(objects, int(id), &contact_body::id);
    slide_state slide{s.sliding, s.slide_velocity, s.saved_position[2], difficulty};
    auto result = walking_contact(*self, objects, slide, m.scene.random, *this);
    s.sliding = slide.active;
    s.slide_velocity = slide.velocity;
    return result.blocked;
  }
  void animate(model_instance &pose) override {
    if(auto &animate = m.bodies.at(id)->animate) {
      animate(pose);
    }
  }
  void feet(walking_state &s, model_instance &pose) override {
    auto const &rig{m.rigs[id]};
    // The original reads the camera retained by the preceding view update,
    // including the chassis eye offset, rather than the moving cockpit joint.
    auto const &eye{m.camera_position};
    update_footsteps(m.feet(id), *rig.profile, *rig.root, pose.transforms(),
                     m.walker(id)->controller().playback().state(), s.position, s.angles, eye, s.player,
                     s.rate, *this);
  }
  void spread_damage(int16_t maximum, int16_t odds) override {
    m.effects.spread_damage(id, maximum, odds);
  }
  void avoid(int16_t &turn, int16_t &desired, bool ignore, gait_context const &context) override {
    auto const &w{*m.walker(id)};
    auto const &s{w.state()};
    avoidance_state self;
    self.id = id;
    self.position = s.position;
    self.angles = s.angles;
    self.speed = s.speed;
    self.bias = s.bias;
    self.reverse_speed = w.controller().profile().field(2);
    self.unstick = context.backoff;
    self.backing = context.backing;
    self.leader_player = m.scene.actors[id].group == 0;
    std::vector<avoidance_body> others;
    for(auto const &c : m.contacts()) {
      others.push_back({c.id, c.position, c.collision_radius, c.waiting});
    }
    steering_command command{turn, desired, 0};
    avoid_obstacles(self, others, firing_line, command, ignore, *this);
    turn = command.turn;
    desired = command.speed;
  }
};
auto mission_motion::ram_move(size_t id, int16_t delta, unsigned int difficulty)->bool {
  auto w = walker(id);
  if(!w || scene.actors[id].waiting) {
    return false;
  }
  callbacks cb{*this, id};
  cb.difficulty = difficulty;
  bool hit = w->ram_move(*rigs[id].pose, delta, cb);
  sync(id);
  return hit;
}
void mission_motion::move(size_t id, int16_t delta, unsigned int difficulty) {
  auto w = walker(id);
  if(!w || scene.actors[id].waiting) {
    return;
  }
  callbacks cb{*this, id};
  cb.difficulty = difficulty;
  w->move(*rigs[id].pose, delta, scene.random, cb);
  sync(id);
}
auto mission_motion::drive(size_t id, int16_t turn, int16_t desired, int16_t delta, gait_context context,
                           bool ignore_obstacles)->gait_context {
  auto w = walker(id);
  if(!w || scene.actors[id].waiting) {
    return context;
  }
  callbacks cb{*this, id};
  cb.firing_line = firing_line_;
  auto const &p{w->state().position};
  context.normal = scene.ground.normal_at(p[0], p[1]);
  w->drive(turn, desired, delta, context, cb, ignore_obstacles);
  sync(id);
  return context;
}
auto mission_motion::pilot(size_t id, int16_t turn, int16_t axis, int16_t delta, gait_context context,
                           bool incremental, int16_t direction)->gait_context {
  auto w = walker(id);
  if(!w || scene.actors[id].waiting) {
    return context;
  }
  callbacks cb{*this, id};
  auto const &p{w->state().position};
  context.normal = scene.ground.normal_at(p[0], p[1]);
  w->pilot(turn, axis, delta, context, cb, incremental, direction);
  sync(id);
  return context;
}
} // namespace earthsiege2

#include "mission_combat.h"
#include <algorithm>
#include <numeric>
#include <tuple>
#include "simulation/animation_thread.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
namespace {
auto difference(vec3<int32_t> const &a, vec3<int32_t> const &b)->vec3<int32_t> {
  vec3<int32_t> r;
  for(size_t i{0}; i < 3; ++i) {
    r[i] = wrap_long(int64_t(a[i]) - b[i]);
  }
  return r;
}
} // anonymous namespace
struct mission_combat::body {
  std::unique_ptr<herc_combat> herc;
  std::unique_ptr<structure_health> structure;
  std::unique_ptr<component_health> flyer;
  damage_table table;
  object_impact_state impact;
  std::unique_ptr<collision_geometry> collision;
  std::vector<component_anchor> anchors;
  std::vector<std::unique_ptr<animation_thread>> threads;
};
struct mission_combat::callbacks : herc_damage_effects,
                                   herc_impact_world,
                                   object_impact_world,
                                   structure_effects {
  mission_combat &m;
  size_t id;
  callbacks(mission_combat &m, size_t id)
    : m{m},
      id{id} {}
  auto component_position(size_t i)->vec3<int32_t> override {
    auto &b{*m.bodies.at(id)};
    auto frame = m.world(id);
    if(b.herc) {
      return b.herc->component_position(i, frame);
    }
    if(b.structure) {
      auto const &t{m.structures.at(m.scene.actors[id].type)};
      return i < t.components.size() ? transform_point(vector_cast<int32_t>(t.components[i].position), frame)
                                     : frame.translation;
    }
    if(i >= b.anchors.size()) {
      return frame.translation;
    }
    auto const &a{b.anchors[i]};
    if(a.part > 0) {
      auto const &rig{m.rigs[id]};
      auto node = model_part_node(*rig.root, a.part);
      if(node >= 0) {
        frame = compose_transforms(rig.pose->transforms().at(node), frame);
      }
    }
    return transform_point(vector_cast<int32_t>(a.centre), frame);
  }
  void damage(size_t i, int16_t amount, int attacker) override {
    m.component_damage(id, int16_t(i), amount, attacker);
  }
  void damage(int16_t i, int16_t amount, int attacker) override {
    m.component_damage(id, i, amount, attacker);
  }
  auto collision(projectile_ray const &ray)->std::optional<component_hit> override {
    auto &b{*m.bodies[id]};
    if(b.herc) {
      return b.herc->hit(ray, m.world(id));
    }
    if(!b.collision) {
      return {};
    }
    auto const &rig{m.rigs[id]};
    auto active = b.structure ? std::span<int16_t const>{b.structure->active}
                  : b.flyer ? std::span<int16_t const>{b.flyer->active}
                              : std::span<int16_t const>{};
    return b.collision->hit(*rig.root, rig.pose->transforms(),
                            compose_transforms(m.world(id), inverse_transform(ray.frame)), ray.length,
                            ray.slack, active);
  }
  auto volume(projectile_ray const &ray)->std::optional<int32_t> override {
    auto const &rig{m.rigs[id]};
    auto const &shape{std::get<shape_part>(rig.root->content)};
    if(!shape.collision) {
      return {};
    }
    return grid_ray_distance(*shape.collision, m.world(id), rig.root->header.radius, ray.frame, ray.length,
                             ray.slack);
  }
  auto effect_available()->bool override {
    return m.events.effect_available();
  }
  void effect(int16_t type, vec3<int32_t> const &p) override {
    m.notify(combat_event_kind::impact, int(id), -1, type, p);
  }
  void effect(int16_t type, vec3<int32_t> const &p, bool attached) override {
    m.notify(combat_event_kind::impact, attached ? int(id) : -1, -1, type, p);
  }
  void message(int type) override {
    m.notify(combat_event_kind::message, int(id), -1, type);
  }
  void shake() override {
    m.shake(id, 1);
  }
  void debris(int group, vec3<int32_t> const &p) override {
    m.notify(combat_event_kind::debris, int(id), -1, group, p);
  }
  void destroyed(size_t i, bool &major) override {
    auto &b{*m.bodies[id]};
    auto const &piece{(b.herc ? b.herc->table : b.table).pieces.at(i)};
    // Destruction transforms the anchor through the composed bone/world frame.
    // Aim points round those transforms separately. They can differ by one unit.
    auto frame = m.component_frame(id, i);
    auto p = frame.translation;
    if(piece.sequence >= 0) {
      if(!major) {
        if(piece.flags & 2) {
          m.notify(combat_event_kind::release_fires, int(id));
          m.notify(combat_event_kind::fire, int(id), int(i), -1, p);
        } else if(piece.flags & 8) {
          m.notify(combat_event_kind::fire, int(id), int(i), -2, p);
        }
      }
      m.rigs[id].pose->cell_frames().at(piece.sequence) = 2;
    }
    if(!major) {
      int type{10};
      if(piece.flags & 4) {
        major = true;
        type = 17;
      }
      if(effect_available()) {
        effect(type, p);
      }
    }
    combat_event e{combat_event_kind::debris, int(id), -1, piece.debris < 0 ? 2 : piece.debris, p};
    e.frame = frame;
    // Flyer_ComponentDamageWrite installs carrier velocity only during the
    // component cascade. The later projectile-hit debris uses no carrier.
    e.inherit_velocity = m.scene.actors[id].kind == actor_kind::flyer;
    m.events.emit(e);
  }
  void weapon(size_t slot, int16_t, int16_t after) override {
    m.notify(combat_event_kind::weapon_changed, int(id), int(slot), after);
  }
  void lost_mount(size_t slot) override {
    m.notify(combat_event_kind::mount_debris, int(id), int(slot), 0);
  }
  void destroy_mount(size_t component) override {
    auto &h{*m.bodies.at(id)->herc};
    for(size_t i{0}; i < h.mounts.size(); ++i) {
      if(size_t(19 + h.mounts[i].slot) == component) {
        auto &w{h.weapons.at(i)};
        if(w.destroyed) {
          return;
        }
        w.destroyed = true;
        w.model_present = false;
        m.notify(combat_event_kind::mount_debris, int(id), int(i), 1);
        m.notify(combat_event_kind::weapon_changed, int(id), int(i), 256);
        return;
      }
    }
  }
  void recover_mount(size_t component, int16_t condition) override {
    auto const &h{*m.bodies.at(id)->herc};
    for(size_t i{0}; i < h.mounts.size(); ++i) {
      if(size_t(19 + h.mounts[i].slot) == component && h.weapons[i].id) {
        m.recovered_weapons.push_back({int16_t(h.weapons[i].id), condition});
        return;
      }
    }
  }
  void remove_shadow(size_t i) override {
    m.notify(combat_event_kind::shadow_removed, int(id), int(i));
  }
  void credit(int attacker, bool stopped, bool dead) override {
    if(attacker >= 0) {
      if(auto h = m.herc(attacker)) {
        auto victim = m.unit(id);
        victim.destroyed = dead;
        auto report = credit_neutralisation(h->score, m.unit(attacker), victim,
                                            m.player_id ? &m.unit(*m.player_id) : nullptr, stopped);
        if(report.attacker_message >= 0) {
          m.notify(combat_event_kind::squad_message, attacker, 0, report.attacker_message);
        }
        if(report.victim_message >= 0) {
          m.notify(combat_event_kind::squad_message, int(id), 1, report.victim_message);
        }
        if(report.squadmate_downed) {
          m.notify(combat_event_kind::squadmate_downed, int(id), attacker);
        }
      }
    }
    m.notify(combat_event_kind::credit, int(id), attacker, (stopped ? 1 : 0) | (dead ? 2 : 0));
  }
  void report(bool dead) override {
    m.sync(id);
    m.notify(combat_event_kind::report, int(id), -1, dead);
  }
  void action() override {
    m.notify(combat_event_kind::defeat_action, int(id));
  }
  void install(herc_state state) override {
    m.notify(combat_event_kind::state_changed, int(id), -1, int(state));
  }
  void release_target(int) override {
    m.select_target(id, -1);
  }
  void pump() override {}
  void neutralised(int owner, bool was_dead) override {
    if(owner >= 0 && m.player_id == size_t(owner) && m.unit(owner).target == int(id) && !was_dead) {
      message(0x2e);
    }
    credit(owner, false, true);
    report(true);
    action();
  }
  void explosion(int type, vec3<int32_t> const &p) override {
    effect(int16_t(type), p);
  }
  void debris(size_t i) override {
    auto const &t{m.structures.at(m.scene.actors[id].type).components.at(i)};
    auto p = transform_point(vector_cast<int32_t>(t.fire_point), m.world(id));
    debris(t.debris, p);
    if(t.debris > 5) {
      debris(10, p);
      debris(12, p);
    }
  }
  void fire(int shape, vec3<int16_t> const &p) override {
    combat_event e{combat_event_kind::fire, int(id), -1, shape,
                   transform_point(vector_cast<int32_t>(p), m.world(id))};
    e.local = p;
    m.events.emit(e);
  }
  void pose(int delta) override {
    auto &b{*m.bodies[id]};
    for(auto &thread : b.threads) {
      thread->step(int16_t(delta));
      thread->apply(*m.rigs[id].pose);
    }
    m.rigs[id].pose->update();
  }
};
mission_combat::mission_combat(resource_store const &resources, mission_scene &s,
                               std::span<model_rig const> r, std::span<squad_member const> squad,
                               combat_events &e, std::function<model_rig(size_t)> rebuild, bool initialize)
    : scene{s},
      rigs{r.begin(), r.end()},
      structures{read_structure_types(resources.read("dat/bases.dat"))},
      events{e},
      rebuild_model{std::move(rebuild)},
      catalog{resources} {
  if(rigs.size() != scene.actors.size()) {
    throw std::runtime_error{"combat rig count differs from scene"};
  }
  auto base_collision = read_collision_library(resources.read("dat/basecol.dat"));
  bodies.reserve(rigs.size());
  for(size_t id{0}; id < rigs.size(); ++id) {
    auto const &a{scene.actors[id]};
    auto const &rig{rigs[id]};
    if(!rig.root || !rig.pose) {
      throw std::runtime_error{"combat requires complete rigs"};
    }
    if(a.kind == actor_kind::herc && a.group == 0 && a.slot == 0) {
      player_id = id;
    }
    auto b = std::make_unique<body>();
    b->impact.position = a.position;
    b->impact.shape_radius = rig.root->header.radius;
    std::vector<collision_node> spheres;
    if(a.kind == actor_kind::herc) {
      b->herc = std::make_unique<herc_combat>(resources, catalog, a, rig);
    } else if(a.kind == actor_kind::structure) {
      auto const &t{structures.at(a.type)};
      b->structure = std::make_unique<structure_health>(t);
      auto &h{*b->structure};
      h.position = a.position;
      h.timer = t.cell_interval;
      h.radar = a.type == 5 || a.type == 6 || a.type == 29 || a.type == 30;
      if(a.condition >= 0) {
        for(size_t i{0}; i < h.parts.size(); ++i) {
          h.parts[i].damage = wrap_word((100 - int(a.condition)) * t.components[i].maximum_damage / 100);
        }
      }
      if(!a.condition) {
        h.dead = true;
        h.radar = false;
        h.hulk = t.hulk >= 0;
      }
      b->impact.hulk = t.hulk;
      b->impact.body_radius = t.hit_radius;
      b->impact.invulnerable = t.invulnerable;
      b->impact.spheres = t.collision;
      spheres = base_collision.at(a.type);
      auto const &shape{std::get<shape_part>(rig.root->content)};
      if(shape.animation && !h.hulk) {
        for(int i{0}; i < t.threads; ++i) {
          auto thread = std::make_unique<animation_thread>(*shape.animation);
          thread->set(i);
          thread->set_rate(t.thread_rates.at(i));
          if(i == 1) {
            thread->seek(1, 6000);
          }
          // Construction seeks cursors only. The native update applies a pose
          // when it first steps the thread, not while creating the building.
          b->threads.push_back(std::move(thread));
        }
      }
    } else {
      auto stem = a.model.substr(4, a.model.size() - 8);
      if(resources.find("dmg/" + stem + ".dmg")) {
        b->table = read_damage_table(resources.read("dmg/" + stem + ".dmg"));
        b->flyer = std::make_unique<component_health>(b->table);
      }
      if(resources.find("col/" + stem + ".col")) {
        spheres = read_collision_model(resources.read("col/" + stem + ".col"));
      }
    }
    for(auto const &node : spheres) {
      for(auto const &cluster : node.clusters) {
        if(cluster.component < 0) {
          throw std::runtime_error{"negative component in scene collider"};
        }
        if(b->anchors.size() <= size_t(cluster.component)) {
          b->anchors.resize(size_t(cluster.component) + 1);
        }
        auto bound = cluster_bound(cluster.spheres);
        b->anchors[cluster.component] = {node.part, {bound[0], bound[1], bound[2]}};
      }
    }
    if(!spheres.empty()) {
      b->collision = std::make_unique<collision_geometry>(std::move(spheres));
    }
    bodies.push_back(std::move(b));
  }
  auto order = mission_object_order(scene);
  unit_index.resize(rigs.size());
  for(auto id : order) {
    unit_index[id] = units.size();
    sensor_unit u;
    u.id = int(id);
    u.los.resize(rigs.size());
    auto const &a{scene.actors[id]};
    if(a.kind == actor_kind::structure) {
      // Base_Construct sets +0xa5 for plain structures and radars only.
      static std::array<int, 37> constexpr passive{0, 1, 2, 3, 4, 5, 6, 7, 9, 12, 13, 14, 15,
                                                   16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28,
                                                   29, 30, 31, 33, 36, 37, 38, 39, 40, 41, 42};
      u.unarmed = std::ranges::find(passive, a.type) != passive.end() || a.type == 43 || a.type == 44;
    }
    units.push_back(std::move(u));
  }
  refresh();
  if(initialize) {
    initialize_conditions(squad);
  }
}
void mission_combat::initialize_conditions(std::span<squad_member const> squad) {
  for(auto const &u : units) {
    if(auto id = size_t(u.id); auto h = herc(id)) {
      auto const &a{scene.actors[id]};
      callbacks cb{*this, id};
      if(a.group == 0 && a.roster >= 0 && size_t(a.roster) < squad.size()) {
        h->squad_condition(squad[a.roster].condition);
      } else {
        h->starting_condition(a.condition, damage_context(id, -1), scene.random, cb);
      }
      sync(id);
    }
  }
}
mission_combat::~mission_combat() = default;
auto mission_combat::anchor(size_t id, size_t component) const->component_anchor {
  if(auto h = herc(id)) {
    return h->anchor(component);
  }
  auto const &a{bodies.at(id)->anchors};
  return component < a.size() ? a[component] : component_anchor{};
}
auto mission_combat::component_frame(size_t id, size_t component) const->model_transform {
  if(auto h = herc(id)) {
    return h->component_frame(component, world(id));
  }
  auto a = anchor(id, component);
  auto frame = world(id);
  if(a.part >= 0) {
    auto const &rig{rigs.at(id)};
    auto node = model_part_node(*rig.root, a.part);
    if(node >= 0) {
      frame = compose_transforms(rig.pose->transforms()[node], frame);
    }
  }
  frame.translation = transform_point(vector_cast<int32_t>(a.centre), frame);
  return frame;
}
auto mission_combat::herc(size_t id)->herc_combat * {
  return bodies.at(id)->herc.get();
}
auto mission_combat::herc(size_t id) const->herc_combat const * {
  return bodies.at(id)->herc.get();
}
auto mission_combat::structure(size_t id) const->structure_health const * {
  return bodies.at(id)->structure.get();
}
auto mission_combat::unit(size_t id)->sensor_unit & {
  return units.at(unit_index.at(id));
}
auto mission_combat::unit(size_t id) const->sensor_unit const & {
  return units.at(unit_index.at(id));
}
auto mission_combat::world(size_t id) const->model_transform {
  auto const &a{scene.actors.at(id)};
  auto frame = rotation_transform({a.pitch, a.roll, a.heading});
  frame.translation = a.position;
  return frame;
}
auto mission_combat::target_point(size_t id) const->vec3<int32_t> {
  auto frame = world(id);
  if(auto h = herc(id)) {
    auto node = model_part_node(*rigs[id].root, h->profile().field(10));
    if(node >= 0) {
      return transform_point(rigs[id].pose->transforms().at(node).translation, frame);
    }
  } else if(scene.actors[id].kind == actor_kind::structure) {
    frame.translation[2] = wrap_long(int64_t(frame.translation[2]) + unit(id).sight_height);
  }
  return frame.translation;
}
auto mission_combat::component_point(size_t id, size_t component)->vec3<int32_t> {
  callbacks cb{*this, id};
  return cb.component_position(component);
}
auto mission_combat::rocket_components(size_t id)->std::vector<rocket_component> {
  auto &b{*bodies.at(id)};
  auto active = b.herc ? std::span<int16_t const>{b.herc->health.components.active}
                : b.structure ? std::span<int16_t const>{b.structure->active}
                              : std::span<int16_t const>{};
  std::vector<rocket_component> result;
  for(size_t i{0}; i < active.size(); ++i) {
    result.push_back({bool(active[i]), component_point(id, i)});
  }
  return result;
}

void mission_combat::notify(combat_event_kind kind, int id, int other, int value,
                            std::optional<vec3<int32_t>> p) {
  events.emit({kind, id, other, value, p.value_or(id >= 0 ? scene.actors.at(id).position : vec3<int32_t>{})});
}
void mission_combat::sync(size_t id) {
  auto &a{scene.actors[id]};
  auto &b{*bodies[id]};
  auto &u{unit(id)};
  u.group = a.group;
  u.side = a.side;
  u.position = a.position;
  u.heading = a.heading;
  u.waiting = a.waiting;
  u.player = player_id == id;
  u.leader_player = a.group == 0;
  b.impact.position = a.position;
  b.impact.shape_radius = rigs[id].root->header.radius;
  if(b.herc) {
    auto &h{*b.herc};
    u.kind = combat_kind::herc;
    h.health.position = a.position;
    u.destroyed = h.health.destroyed;
    u.immobile = h.health.immobile;
    u.collapsed = h.collapsed;
    u.target = h.health.target;
    u.active = h.health.radar;
    auto node = model_part_node(*rigs[id].root, h.profile().field(10));
    u.sight_height = node >= 0 ? rigs[id].pose->transforms().at(node).translation[2] : 500;
  } else if(b.structure) {
    auto const &t{structures.at(a.type)};
    auto const &h{*b.structure};
    u.kind = ground_vehicle_type(a.type) ? combat_kind::other : combat_kind::structure;
    u.descriptor = false;
    u.destroyed = h.dead;
    u.immobile = false;
    u.invulnerable = t.invulnerable;
    u.active = h.radar;
    u.sight_height = t.aim_height;
    // Every structure vtable uses Base_GetAimNodeTransform (00403548),
    // including animated radar masts and turrets. The second getter can
    // overwrite the first endpoint before the LOS routine reads its height.
    u.shared_sight_transform = true;
    // All structure-class vtables retain Base_BearingInSensorArc_Always,
    // including the mobile vehicles serialized in the base catalogue.
    u.omnidirectional = true;
    b.impact.dead = h.dead;
    b.impact.stages = h.parts.empty() ? 0 : h.parts[0].stages;
    a.destruction_stages = b.impact.stages;
  } else {
    u.kind = combat_kind::aircraft;
    u.destroyed = b.impact.dead;
  }
  a.destroyed = u.destroyed;
}
void mission_combat::refresh() {
  for(size_t i{0}; i < bodies.size(); ++i) {
    sync(i);
  }
}
void mission_combat::settings(int level, bool infinite, bool invulnerable) {
  if(level < 0 || level > 3) {
    throw std::runtime_error{"mission difficulty outside 0..3"};
  }
  difficulty = level;
  unlimited = infinite;
  player_invulnerable = invulnerable;
}
void mission_combat::select_target(size_t id, int target) {
  auto &u{unit(id)};
  if(u.target == target) {
    return;
  }
  if(u.target >= 0) {
    --unit(u.target).holders;
  }
  u.target = target;
  if(target >= 0) {
    ++unit(target).holders;
  }
  if(auto h = herc(id)) {
    h->health.target = target;
    h->power.changed = true;
  }
}
auto mission_combat::damage_context(size_t id, int attacker) const->herc_damage_context {
  auto c = herc(id)->context();
  c.player = player_id == id;
  c.invulnerable = player_invulnerable;
  c.action = unit(id).defeat_action;
  c.attacker_player = attacker >= 0 && player_id == size_t(attacker);
  c.selected = c.attacker_player && unit(attacker).target == int(id);
  return c;
}
auto mission_combat::impact_context(size_t id) const->herc_impact_context {
  auto const &a{scene.actors[id]};
  auto const &p{herc(id)->profile()};
  return {{a.pitch, a.roll, a.heading}, p.field(22), p.field(24), player_id == id, p.field(84) != 0, a.side};
}
void mission_combat::component_damage(size_t id, int16_t index, int16_t amount, int attacker) {
  auto &b{*bodies.at(id)};
  callbacks cb{*this, id};
  if(b.herc) {
    b.herc->damage(index, amount, attacker, damage_context(id, attacker), scene.random, cb);
  } else if(b.structure) {
    damage_structure(*b.structure, structures.at(scene.actors[id].type), index, amount, attacker,
                     scene.random, cb);
  } else if(b.flyer && b.flyer->apply(b.table, index, amount, scene.random, cb) && index == 0) {
    if(attacker >= 0 && player_id == size_t(attacker) && unit(attacker).target == int(id) && !b.impact.dead) {
      cb.message(0x2e);
    }
    cb.credit(attacker, false, true);
    b.impact.dead = true;
    unit(id).active = false;
    scene.actors[id].position[2] = -100000;
    cb.report(true);
    cb.action();
    // Flyer_ComponentDamageWrite installs the dead descriptor immediately,
    // even when damage arrives after this aircraft has already had its tick.
    notify(combat_event_kind::aircraft_destroyed, int(id));
  }
  sync(id);
}
auto mission_combat::terrain(projectile_ray const &r)->std::optional<int32_t> {
  if(auto p = scene.ground.ray(r.frame.translation, transform_point({0, r.length, 0}, r.frame))) {
    return fast_distance(difference(*p, r.frame.translation));
  }
  return {};
}
auto mission_combat::receive(hit_body &hit, projectile_ray const &ray, model_transform const &)->int32_t {
  auto id = size_t(hit.id);
  auto &b{*bodies.at(id)};
  callbacks cb{*this, id};
  int32_t distance{0};
  if(b.herc) {
    distance =
        hit_herc(b.herc->health, b.herc->table, b.herc->impact, impact_context(id), ray, scene.random, cb);
  } else {
    auto shot = ray;
    b.impact.stash = ray.stashed_armour;
    distance = hit_object(b.impact, b.structure ? impact_kind::building : impact_kind::flyer, shot,
                          scene.random, cb);
  }
  sync(id);
  static_cast<combatant &>(hit) = unit(id);
  return distance;
}
auto mission_combat::overall_damage(size_t id) const->int {
  auto const &b{*bodies.at(id)};
  if(b.herc) {
    return b.herc->health.components.overall_percent(b.herc->table);
  }
  if(b.structure) {
    return b.structure->fraction(structures.at(scene.actors.at(id).type));
  }
  return b.flyer ? b.flyer->overall_percent(b.table) : 0;
}
auto mission_combat::snapshot() const->std::vector<hit_body> {
  std::vector<hit_body> result;
  for(auto const &u : units) {
    hit_body b;
    static_cast<combatant &>(b) = u;
    b.waiting = u.waiting;
    b.action = u.action;
    b.action_blocked = u.action_held;
    auto const &a{scene.actors[u.id]};
    b.radius = a.kind == actor_kind::herc ? herc(u.id)->profile().field(110)
               : a.kind == actor_kind::structure ? structures.at(a.type).hit_radius
                                                 : 0;
    result.push_back(std::move(b));
  }
  return result;
}
auto mission_combat::ray(projectile_ray shot, int excluded)->int32_t {
  refresh();
  auto targets = snapshot();
  int wingman{-1};
  // 423974 searches the player's group in slot order. A squadmate hit
  // directly answers for themselves in react_to_fire.
  if(player_id && shot.owner == int(*player_id)) {
    auto const &player = unit(*player_id);
    int closest{100000};
    for(auto id : scene.groups.at(player.group).actors) {
      auto const &member = unit(id);
      if(member.player || member.immobile || member.destroyed) {
        continue;
      }
      auto distance = combat_distance(member, player);
      if(distance < closest) {
        closest = distance;
        wingman = member.id;
      }
    }
  }
  auto result = deliver_shot(targets, shot, excluded, difficulty, wingman, scene.random, *this);
  if(result.engaged && shot.owner >= 0) {
    unit(shot.owner).engaged = true;
  }
  return result.distance;
}
auto mission_combat::explosion(vec3<int32_t> const &p, int32_t radius, int16_t damage, int owner,
                               int excluded)->bool {
  refresh();
  auto targets = snapshot();
  return deliver_blast(targets, p, radius, damage, owner, excluded, *this);
}
void mission_combat::blast_damage(int id, int16_t damage, vec3<int32_t> const &p, int16_t radius, int owner) {
  if(!radius) {
    return;
  }
  // Walking contacts can publish a tentative position before movement returns.
  // Shield facing and component falloff must use that same current position.
  sync(id);
  auto &b{*bodies.at(id)};
  callbacks cb{*this, size_t(id)};
  if(b.herc) {
    blast_herc(b.herc->health, impact_context(id), damage, p, radius, owner, scene.random, cb);
  } else {
    auto active = b.structure ? std::span<int16_t const>{b.structure->active}
                  : b.flyer ? std::span<int16_t const>{b.flyer->active}
                              : std::span<int16_t const>{};
    blast_object(b.impact, b.structure ? impact_kind::building : impact_kind::flyer, active, damage, p,
                 radius, owner, scene.random, cb);
  }
  sync(id);
}
void mission_combat::engage(int id) {
  notify(combat_event_kind::engagement, id);
}
void mission_combat::friendly_warning(int id) {
  notify(combat_event_kind::friendly_fire, id);
}
void mission_combat::taking_fire(int id, int owner, int16_t damage) {
  if(!herc(id) && owner >= 0) {
    share(id, owner);
  }
  notify(combat_event_kind::taking_fire, id, owner, damage);
}
auto mission_combat::effect_available()->bool {
  return events.effect_available();
}
void mission_combat::effect(int16_t type, vec3<int32_t> const &p, int owner) {
  combat_event e{combat_event_kind::impact, owner, -1, type, p};
  e.play_sound = false;                                                        // hit_world callback is the terrain-only impact.
  events.emit(e);
}
void mission_combat::blocked(int owner, int obstacle) {
  notify(combat_event_kind::blocked, owner, obstacle);
}
auto mission_combat::clear_ray(vec3<int32_t> const &from, vec3<int32_t> const &to)->bool {
  return !scene.ground.ray(from, to);
}
void mission_combat::sighted(int observer, int target) {
  notify(combat_event_kind::sighted, observer, target);
}
auto mission_combat::line_of_sight(int from, int to)->bool {
  return sensor_line_of_sight(unit(from), unit(to), scene.random, *this);
}
void mission_combat::tone(int type) {
  notify(combat_event_kind::sound_local, source, -1, type);
}
void mission_combat::share(size_t observer, size_t target) {
  share_contact(units, unit(observer), unit(target), *this);
}
void mission_combat::tick_detection(int16_t delta) {
  refresh();
  tick_sensors(units, delta, scene.random, *this);
}
auto mission_combat::tick_systems(size_t id, int16_t delta, int32_t clock,
                                  std::function<void(std::span<shot_request const>)> const &deliver)
->std::vector<shot_request> {
  auto h = herc(id);
  if(!h || scene.actors[id].waiting) {
    return {};
  }
  sync(id);
  systems_context c;
  c.player = player_id == id;
  c.flyer = h->profile().field(78);
  c.active = h->health.radar;
  c.unlimited = unlimited && c.player;
  auto pod{[&](int type){
    return std::ranges::any_of(h->weapons, [&](auto const &w){return w.id == type && !w.destroyed;});
  }};
  c.own_jammer_pod = pod(18);
  c.own_jammer_button = h->ecm_enabled;
  if(pod(29)) {
    auto at = std::ranges::find_if(h->weapons, [](auto const &w){return w.id == 29;});
    c.targeting_damage = at->cached_damage;
  }
  if(!h->impact.rating_valid) {
    unit(id).rating = h->combat_rating();
    h->impact.rating_valid = true;
  }
  auto &u{unit(id)};
  combatant const *target{nullptr};
  if(u.target >= 0) {
    sync(u.target);
    auto &t{unit(u.target)};
    target = &t;
    if(c.own_jammer_pod && h->ecm_enabled) {
      t.action_held = true;
    }
    c.target_active = t.active;
    if(auto enemy = herc(u.target)) {
      c.target_jammer = enemy->power.own_jammer;
    }
  }
  source = int(id);
  h->power.tone_seen = tone_seen;
  h->power.tone_phase = tone_phase;
  auto shots = h->systems(c, u, target, world(id), delta, clock, scene.random, *this, deliver);
  tone_seen = h->power.tone_seen;
  tone_phase = h->power.tone_phase;
  source = -1;
  sync(id);
  return shots;
}
void mission_combat::airframe_contact(size_t id, int16_t component, vec3<int32_t> const &p, int16_t armour,
                                      int16_t shield) {
  auto h = herc(id);
  if(!h) {
    return;
  }
  projectile_ray ray;
  ray.armour = armour;
  ray.shield = shield;
  ray.owner = -1;
  ray.effects = {11, 11, 11, 11, 0, 1, 4, 5, 0, 1, 4, 5};
  callbacks cb{*this, id};
  direct_herc_damage(h->health, h->table, impact_context(id), component, p, ray, scene.random, cb);
  sync(id);
}
void mission_combat::seek_building(size_t id, int sequence, uint16_t fraction) {
  auto &threads{bodies.at(id)->threads};
  if(size_t(sequence) < threads.size()) {
    threads[sequence]->seek(int16_t(sequence), int16_t(fraction));
  }
}
void mission_combat::pose_building(size_t id) {
  callbacks cb{*this, id};
  cb.pose(100);
}
void mission_combat::tick_building(size_t id, int16_t delta, int detail, bool idle) {
  auto &b{*bodies.at(id)};
  if(!b.structure || scene.actors[id].waiting) {
    return;
  }
  auto &a{scene.actors[id]};
  auto &h{*b.structure};
  auto const &t{structures.at(a.type)};
  bool was_hulk = h.hulk;
  h.position = a.position;
  callbacks cb{*this, id};
  auto const &shape{std::get<shape_part>(rigs[id].root->content)};
  std::vector<uint16_t> counts(shape.cell_frame_counts.begin(), shape.cell_frame_counts.end());
  tick_structure(h, t, rigs[id].pose->cell_frames(), counts, {a.pitch, a.roll, a.heading}, delta, detail,
                 scene.random, cb, idle);
  a.position = h.position;
  if(h.hulk && !was_hulk) {
    if(!rebuild_model) {
      throw std::runtime_error{"structure collapse requires a model replacement service"};
    }
    a.model = "dgs/bhulks.dgs";
    a.root = t.hulk;
    a.condition = 0;
    a.cells.clear();
    b.threads.clear();
    rigs[id] = rebuild_model(id);
    a.radius = rigs[id].root->header.radius;
    notify(combat_event_kind::model_changed, int(id));
  }
  sync(id);
}
void mission_combat::detonate_rammer(size_t id) {
  // Mech_RamMove (0x41e506) excludes the rammer from its area blast, then
  // destroys its remaining components with the rammer itself as attacker.
  explosion(scene.actors.at(id).position, 3000, 2000, -1, int(id));
  auto h = herc(id);
  for(size_t i{0}; i < h->health.components.active.size(); ++i) {
    if(h->health.components.active[i]) {
      component_damage(id, int16_t(i), 32000, int(id));
    }
  }
}
void mission_combat::bump(size_t id) {
  notify(combat_event_kind::bump, int(id));
}
void mission_combat::blast(size_t id, int16_t amount, vec3<int32_t> const &p, int16_t radius, int owner) {
  blast_damage(int(id), amount, p, radius, owner);
}
void mission_combat::damage(size_t id, int16_t index, int16_t amount) {
  component_damage(id, index, amount, -1);
}
auto mission_combat::developer_damage(size_t id, int16_t index, int16_t amount, int attacker)->bool {
  auto const &b{*bodies.at(id)};
  size_t count = b.herc ? b.herc->health.components.active.size()
                       : b.structure ? b.structure->parts.size() : b.flyer ? b.flyer->active.size() : 0;
  if(index < 0 || size_t(index) >= count) {
    return false;
  }
  component_damage(id, index, amount, attacker);
  return true;
}
void mission_combat::spread_damage(size_t id, int16_t maximum, int16_t odds) {
  if(auto h = herc(id)) {
    callbacks cb{*this, id};
    h->spread_damage(maximum, odds, damage_context(id, -1), scene.random, cb);
    sync(id);
  }
}
void mission_combat::local_sound(size_t id, int type) {
  notify(combat_event_kind::sound_local, int(id), -1, type);
}
void mission_combat::sound(size_t id, int type, vec3<int32_t> const &p) {
  notify(combat_event_kind::sound, int(id), -1, type, p);
}
void mission_combat::step_kick(size_t id) {
  notify(combat_event_kind::step_kick, int(id));
}
void mission_combat::shake(size_t id, int value) {
  notify(combat_event_kind::shake, int(id), -1, value);
}
} // namespace earthsiege2

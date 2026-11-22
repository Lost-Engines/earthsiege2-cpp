#include "mission_effects.h"
#include <algorithm>
#include <cctype>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
namespace {
auto shape_frames(model_part const &p, int sequence)->int {
  return sequence < 0 ? 0 : std::get<shape_part>(p.content).cell_frame_counts.at(sequence);
}
} // anonymous namespace
mission_effects::mission_effects(resource_store const &r, mission_scene &s, mission_combat &c,
                                 combat_events &e, bool m)
    : resources{r},
      scene{s},
      combat{c},
      events{e},
      moon{m},
      explosions{read_explosion_catalog(r.read("dat/explos.dat"))},
      explosion_models{read_model(r.read("dts/explos.dts"))},
      fire_models{read_model(r.read("dts/fire.dts"))},
      weapon_models{read_model(r.read("dts/mechwpn2.dts"))},
      fire_banks{read_fire_banks(r.read("dat/fire.dat"))} {
  // Flat objects are allocated in HERC construction order, before condition
  // writes remove any lost legs. Razor shadows stay at their initial depth.
  for(auto const &unit : combat.ordered_units()) {
    if(auto h = combat.herc(unit.id)) {
      for(size_t i{0}; i < h->health.shadows.size(); ++i) {
        auto slot = ground_pool.allocate();
        if(!slot) {
          throw std::runtime_error{"ground-shape pool is full"};
        }
        auto &g{ground_pool.get(*slot)};
        g.shape = h->profile().raw[112 + i];
        g.actor = unit.id;
        g.shadow = i;
      }
    }
  }
  load_database("def_deb");
  load_database("base_deb");
  if(auto p = combat.player()) {
    camera = scene.actors[*p].position;
  }
}
auto mission_effects::load_database(std::string const &name)->database const & {
  auto at = databases.find(name);
  if(at == databases.end()) {
    at = databases
             .emplace(name, database{read_debris_groups(resources.read("dat/" + name + ".dat")),
                                     read_model(resources.read("dts/" + name + ".dts"))})
             .first;
  }
  return at->second;
}
auto mission_effects::owner_database(int actor)->std::pair<database const *, std::string> {
  if(actor >= 0) {
    auto const &a{scene.actors.at(actor)};
    if(a.kind == actor_kind::structure) {
      return {&load_database("base_deb"), "dba/basetex.dba"};
    }
    if(auto h = combat.herc(actor)) {
      auto const &raw{h->profile().raw};
      std::string name;
      for(size_t i{204}; i < raw.size() && raw[i]; ++i) {
        name += char(std::tolower(raw[i]));
      }
      if(!name.empty() && resources.find("dat/" + name + ".dat")) {
        return {&load_database(name), a.bank};
      }
    }
  }
  return {nullptr, {}};
}
void mission_effects::context(int16_t step, vec3<int32_t> const &eye, int effects_detail, int herc_detail) {
  delta = step;
  camera = eye;
  detail = effects_detail;
  weapon_detail_bias = std::array{2, 2, 1, 1, 0}.at(std::clamp(herc_detail, 0, 4));
}
void mission_effects::sound(combat_event_kind kind, int id, vec3<int32_t> const &point) {
  events.emit({kind, -1, -1, id, point});
}
void mission_effects::impact(int type, vec3<int32_t> const &p, int owner, bool play_sound) {
  if(type < 0) {
    return;
  }
  auto slot = explosion_pool.allocate();
  if(!slot) {
    return;
  }
  auto const &row{explosions.types.at(type)};
  auto &e{explosion_pool.get(*slot)};
  e.type = type;
  e.owner = owner;
  e.position = p;
  e.state.timer = row.interval;
  if(row.light_mode) {
    for(size_t i{0}; i < light_slots.size(); ++i) {
      if(!light_slots[i]) {
        light_slots[i] = effect_light_source{p, int16_t(uint8_t(row.intensity[0])), false, ++light_serial};
        e.light = int(i);
        break;
      }
    }
  }
  if(row.sound >= 0 && play_sound) {
    events.emit({combat_event_kind::presentation_random, -1, -1, 50});
    // Explosion rows index the effects bank after the ten music slots.
    sound(combat_event_kind::sound, row.sound + 10, p);
  }
  if(row.ground_shape) {
    events.emit({combat_event_kind::ground_shape, -1, -1, row.ground_shape, p});
  }
}
void mission_effects::throw_group(int group, model_transform const &frame, database const *alternate,
                                  std::string const &bank, debris_launch const &launch) {
  if(group < 0) {
    return;
  }
  auto const &standard{load_database("def_deb")};
  auto db = &standard;
  std::string binding;
  if(size_t(group) >= standard.groups.size()) {
    group -= int(standard.groups.size());
    db = alternate;
    binding = bank;
  }
  if(!db || size_t(group) >= db->groups.size()) {
    throw std::runtime_error{"missing alternate debris group " + std::to_string(group)};
  }
  throw_debris_group(db->groups[group], frame, launch, scene.random,
                     [&](debris_piece const &p)->debris_state * {
                       auto id = debris_pool.allocate();
                       if(!id) {
                         return nullptr;
                       }
                       auto &e{debris_pool.get(*id)};
                       e.shape = &db->models.roots.at(p.shape);
                       e.alternate = alternate;
                       e.bank = binding;
                       e.alternate_bank = bank;
                       e.state.radius = e.shape->header.radius;
                       return &e.state;
                     });
}
void mission_effects::remove_fire(size_t id) {
  fire_pool.release(id);
  if(!fire_pool.size()) {
    sound(combat_event_kind::sound_stop, 51);
  }
}
void mission_effects::create_fire(combat_event const &event) {
  if(event.actor < 0) {
    return;
  }
  auto slot = fire_pool.allocate_or_replace(
      [](auto const &a, auto const &b){return a.state.loops < b.state.loops;});
  int shape = event.value == -1 ? 0 : event.value == -2 ? 2 : event.value;
  auto &e{fire_pool.get(slot)};
  e.shape = shape;
  if(moon && shape != 1 && shape != 3) {
    // FireEffect_Ctor constructs the base shape before rejecting these fires.
    // Their slots remain occupied until the following draw-phase flush.
    e.tag = 0;
    e.state.timer = e.state.loops = 0;
    fire_pool.defer(slot);
    return;
  }
  e.owner = event.actor;
  e.state.loops = moon ? 5 : 30;
  if(event.other >= 0) {
    auto a = combat.anchor(event.actor, event.other);
    e.part = a.part;
    e.local = a.centre;
  } else {
    e.local = event.local;
  }
  if(fire_pool.size() == 1) {
    sound(combat_event_kind::sound_local, 51);
  }
  update_fire(e);                                                              // The original constructor immediately steps and places the fire.
}
auto mission_effects::update_fire(fire_entry &e)->bool {
  fire_attachment a;
  a.cluster = e.part;
  a.origin = !e.local;
  a.local = e.local.value_or(vec3<int16_t>{});
  a.owner = combat.world(e.owner);
  if(e.part >= 0) {
    auto const &rig{combat.model(e.owner)};
    auto node = model_part_node(*rig.root, e.part);
    if(node >= 0) {
      a.bone = rig.pose->transforms()[node];
    }
  }
  auto result =
      tick_fire(e.state, shape_frames(fire_models.roots.at(e.shape), 0), delta, a, camera, closest_fire);
  if(result.move_sound) {
    sound(combat_event_kind::sound_position, 51, e.state.position);
  }
  return result.finished;
}
void mission_effects::throw_weapon(combat_event const &event) {
  auto h = combat.herc(event.actor);
  auto const &m{h->mounts.at(event.other)};
  if(m.mounting >= 4) {
    return;
  }
  auto const &t{combat.catalog.weapons.at(h->weapons.at(event.other).id)};
  auto slot = debris_pool.allocate();
  if(!slot) {
    return;
  }
  auto &e{debris_pool.get(*slot)};
  e.shape = &weapon_models.roots.at(t.models[2]);
  e.bank = "dba/wpntex.dba";
  e.detail_bias = weapon_detail_bias;
  auto [db, bank] = owner_database(event.actor);
  e.alternate = db;
  e.alternate_bank = bank;
  e.state.radius = e.shape->header.radius;
  auto const &rig{combat.model(event.actor)};
  auto frame = combat.world(event.actor);
  auto node = model_part_node(*rig.root, m.part);
  if(node >= 0) {
    frame = compose_transforms(rig.pose->transforms()[node], frame);
  }
  auto p = m.offset;
  if(m.mounting < 2) {
    p[2] = wrap_word(p[2] + (m.mounting ? -1 : 1) * t.side[2]);
  } else {
    p[0] = wrap_word(p[0] + (m.mounting == 2 ? -1 : 1) * t.side[0]);
  }
  frame.translation = transform_point(vector_cast<int32_t>(p), frame);
  throw_weapon_debris(e.state, frame, combat.target_point(event.actor), m.tail, event.value == 0,
                      scene.random);
}
void mission_effects::handle(combat_event const &e) {
  switch(e.kind) {
  case combat_event_kind::shadow_removed:
    for(auto id = ground_pool.oldest(); id;) {
      auto next = ground_pool.newer(*id);
      auto const &g{ground_pool.get(*id)};
      if(g.actor == size_t(e.actor) && g.shadow == size_t(e.other)) {
        ground_pool.release(*id);
      }
      id = next;
    }
    break;
  case combat_event_kind::ground_shape:
    {
    auto id = ground_pool.allocate();
    if(!id) {
      throw std::runtime_error{"ground-shape pool is full"};
    }
    auto &g{ground_pool.get(*id)};
    g.shape = e.value;
    g.position = e.position;
    break;
  }
  case combat_event_kind::impact:
    impact(e.value, e.position, e.actor, e.play_sound);
    break;
  case combat_event_kind::debris:
    {
    auto [db, bank] = owner_database(e.actor);
    auto frame = e.frame.value_or(model_transform{});
    frame.translation = e.position;
    debris_launch launch;
    if(e.inherit_velocity && e.actor >= 0 && carrier_velocity) {
      launch.carrier = carrier_velocity(e.actor);
    }
    throw_group(e.value, frame, db, bank, launch);
    break;
  }
  case combat_event_kind::mount_debris:
    throw_weapon(e);
    break;
  case combat_event_kind::fire:
    create_fire(e);
    break;
  case combat_event_kind::release_fires:
    for(auto i = fire_pool.oldest(); i;) {
      auto next = fire_pool.newer(*i);
      // FireEffect_ReleaseForOwner queues destruction.
      if(fire_pool.get(*i).owner == e.actor) {
        fire_pool.defer(*i);
      }
      i = next;
    }
    break;
  default:
    break;
  }
}
struct mission_effects::debris_callbacks : debris_world {
  mission_effects &m;
  database const *alternate;
  std::string bank;
  debris_callbacks(mission_effects &m, debris_entry const &e)
      : m{m},
        alternate{e.alternate},
        bank{e.alternate_bank} {}
  auto height(vec3<int32_t> const &p)->int32_t override {
    return m.scene.ground.height_at(p[0], p[1]);
  }
  auto effect_available()->bool override {
    return m.available();
  }
  void impact(int type, vec3<int32_t> const &p) override {
    m.impact(type, p);
  }
  void debris(int group, vec3<int32_t> const &p, int lo, int hi, int speed) override {
    model_transform frame;
    frame.translation = p;
    m.throw_group(group, frame, alternate, bank, {int16_t(lo), int16_t(hi), int16_t(speed), {}});
  }
};
auto mission_effects::oldest(actor_pool p) const->std::optional<size_t> {
  switch(p) {
  case actor_pool::explosions:
    return explosion_pool.oldest();
  case actor_pool::debris:
    return debris_pool.oldest();
  case actor_pool::fire:
    return fire_pool.oldest();
  default:
    return {};
  }
}
auto mission_effects::newer(actor_pool p, size_t id) const->std::optional<size_t> {
  switch(p) {
  case actor_pool::explosions:
    return explosion_pool.newer(id);
  case actor_pool::debris:
    return debris_pool.newer(id);
  case actor_pool::fire:
    return fire_pool.newer(id);
  default:
    return {};
  }
}
auto mission_effects::tick(actor_pool p, size_t id)->bool {
  switch(p) {
  case actor_pool::explosions:
    {
    if(explosion_pool.pending(id)) {
      return false;
    }
    auto &e{explosion_pool.get(id)};
    auto const &t{explosions.types.at(e.type)};
    auto const &s{explosions.shapes.at(t.shape)};
    int old = e.state.frame;
    bool done = tick_explosion(
        e.state, s.sequence, shape_frames(explosion_models.roots.at(t.shape), s.sequence), t.interval, delta);
    if(!done && old != e.state.frame && e.light >= 0) {
      light_slots[e.light]->intensity = uint8_t(explosions.ramp_word(e.type, e.state.frame));
    }
    return done;
  }
  case actor_pool::debris:
    {
    if(debris_pool.pending(id)) {
      return false;
    }
    auto &e{debris_pool.get(id)};
    debris_callbacks c{*this, e};
    return tick_debris(e.state, delta, moon, detail, c);
  }
  case actor_pool::fire:
    return !fire_pool.pending(id) && update_fire(fire_pool.get(id));
  default:
    return false;
  }
}
void mission_effects::defer_remove(actor_pool p, size_t id) {
  switch(p) {
  case actor_pool::explosions:
    explosion_pool.defer(id);
    break;
  case actor_pool::debris:
    debris_pool.defer(id);
    break;
  case actor_pool::fire:
    fire_pool.defer(id);
    break;
  default:
    break;
  }
}
void mission_effects::flush() {
  for(auto &s : light_slots) {
    if(s && s->pending) {
      s.reset();
    }
  }
  explosion_pool.flush([&](explosion_entry const &e){
    if(e.light >= 0) {
      light_slots[e.light]->pending = true;
    }
  });
  debris_pool.flush();
  for(auto i = fire_pool.oldest(); i;) {
    auto next = fire_pool.newer(*i);
    if(fire_pool.pending(*i)) {
      remove_fire(*i);
    }
    i = next;
  }
  closest_fire = INT32_MAX;
}
auto mission_effects::ground_shapes()->std::vector<ground_shape_state *> {
  std::vector<ground_shape_state *> result;
  for(auto id = ground_pool.oldest(); id; id = ground_pool.newer(*id)) {
    result.push_back(&ground_pool.get(*id));
  }
  return result;
}
auto mission_effects::visuals() const->std::vector<effect_visual> {
  std::vector<effect_visual> result;
  for(auto i = explosion_pool.oldest(); i; i = explosion_pool.newer(*i)) {
    auto const &e{explosion_pool.get(*i)};
    auto const &t{explosions.types.at(e.type)};
    auto const &s{explosions.shapes.at(t.shape)};
    effect_visual v;
    v.shape = &explosion_models.roots.at(t.shape);
    v.bank = "dba/explo" + std::to_string(s.bank) + ".dba";
    v.placement.translation = e.position;
    v.sequence = s.sequence;
    v.frame = e.state.frame;
    v.pool = 5;
    // EXPLOS.DAT +0x26 is a flag; Explosion_Construct maps it to
    // render class 2 or 8, which select different distance limits and ramps.
    v.tag = t.render_class_flag ? 8 : 2;
    if(e.owner >= 0) {
      v.owner = size_t(e.owner);
    }
    v.hidden = e.type != 2 && (e.type < 11 || e.type > 14);
    result.push_back(std::move(v));
  }
  for(auto i = debris_pool.oldest(); i; i = debris_pool.newer(*i)) {
    auto const &e{debris_pool.get(*i)};
    effect_visual v;
    v.shape = e.shape;
    v.bank = e.bank;
    v.placement = rotation_transform(e.state.angles);
    v.placement.translation = e.state.position;
    v.detail_bias = e.detail_bias;
    v.pool = 7;
    v.tag = 1;
    result.push_back(std::move(v));
  }
  for(auto i = fire_pool.oldest(); i; i = fire_pool.newer(*i)) {
    auto const &e{fire_pool.get(*i)};
    effect_visual v;
    v.shape = &fire_models.roots.at(e.shape);
    v.bank = "dba/fire" + std::to_string(fire_banks.at(e.shape)) + ".dba";
    v.placement.translation = e.state.position;
    v.sequence = 0;
    v.frame = e.state.frame;
    v.pool = 8;
    v.tag = e.tag;
    v.owner = size_t(e.owner);
    result.push_back(std::move(v));
  }
  return result;
}
auto mission_effects::lights() const->std::vector<effect_light_source> {
  std::vector<effect_light_source> result;
  for(auto const &s : light_slots) {
    if(s) {
      result.push_back(*s);
    }
  }
  return result;
}
auto mission_effects::debris() const->std::vector<debris_snapshot> {
  std::vector<debris_snapshot> result;
  for(auto i = debris_pool.oldest(); i; i = debris_pool.newer(*i)) {
    result.push_back({debris_pool.get(*i).state, debris_pool.pending(*i)});
  }
  return result;
}
auto mission_effects::snapshots() const->std::vector<effect_snapshot> {
  std::vector<effect_snapshot> result;
  for(auto id = explosion_pool.oldest(); id; id = explosion_pool.newer(*id)) {
    auto const &e{explosion_pool.get(*id)};
    auto const &t{explosions.types.at(e.type)};
    result.push_back({5, e.type, e.owner, t.render_class_flag ? 8 : 2, e.state.frame,
                      e.state.timer, 0, explosion_models.roots.at(t.shape).header.radius,
                      e.position, explosion_pool.pending(*id)});
  }
  for(auto id = fire_pool.oldest(); id; id = fire_pool.newer(*id)) {
    auto const &e{fire_pool.get(*id)};
    result.push_back({8, e.shape, e.owner, e.tag, e.state.frame, e.state.timer, e.state.loops,
                      fire_models.roots.at(e.shape).header.radius, e.state.position,
                      fire_pool.pending(*id)});
  }
  return result;
}
} // namespace earthsiege2

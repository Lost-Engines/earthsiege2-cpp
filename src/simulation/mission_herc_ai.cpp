// Live adapters for the original HERC state machine. Semantic leads from the
// MIT-licensed Herculan research are checked against retained instruction traces.
#include "mission_herc_ai.h"
#include <algorithm>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
namespace {
auto ground_distance(vec3<int32_t> const &a, vec3<int32_t> const &b)->int32_t {
  return fast_distance_2d(wrap_long(int64_t(a[0]) - b[0]), wrap_long(int64_t(a[1]) - b[1]));
}
auto offset(vec3<int32_t> p, int16_t bearing, int16_t distance)->vec3<int32_t> {
  p[0] = wrap_long(int64_t(p[0]) + wrap_word((int64_t(distance) * model_cosine(bearing + 16384)) >> 14));
  p[1] = wrap_long(int64_t(p[1]) + wrap_word((int64_t(distance) * model_cosine(bearing)) >> 14));
  return p;
}
} // anonymous namespace
mission_herc_ai::mission_herc_ai(resource_store const &resources, mission_script const &script,
                                 mission_scene &s, mission_combat &c, mission_motion &m, mission_rules &r,
                                 mission_ordnance &o, combat_events &e)
    : scene{s},
      combat{c},
      motion{m},
      rules{r},
      ordnance{o},
      events{e},
      states(s.actors.size()),
      structures{read_structure_types(resources.read("dat/bases.dat"))} {
  for(auto const &u : combat.ordered_units()) {
    ids.push_back(u.id);
  }
  reported_contacts.resize(s.actors.size());
  for(auto id : ids) {
    auto h = combat.herc(id);
    if(!h) {
      continue;
    }
    auto &a{scene.actors[id]};
    auto &v{states[id]};
    v.torso = std::make_unique<torso_controller>(combat.model(id));
    // The original initial animation evaluation includes the parked torso channels.
    v.torso->pose(*combat.model(id).pose);
    motion.bind_animation(id, [torso = v.torso.get()](model_instance &pose){torso->pose(pose);});
    if(a.group != 0) {
      auto const &row{script.table(mission_block::hercs).at(a.roster)};
      v.radar_order = row.at(0) != 0;
      v.cruise = row.at(1);
    }
    v.policy.radar_enabled = h->health.radar;
    combat.unit(id).rating = h->combat_rating();
    install(id, h->health.state);
  }
}
auto mission_herc_ai::guarded_unit(size_t id)->int {
  return rules.order_target(scene.actors.at(id).group);
}
auto mission_herc_ai::player_selection() const->int {
  return combat.player() ? combat.unit(*combat.player()).target : -1;
}
auto mission_herc_ai::send_command(size_t recipient, squad_command const &order, int prior_reply)->bool {
  if(!combat.herc(recipient) || combat.unit(recipient).destroyed || recipient == order.issuer) {
    return false;
  }
  pull(recipient);
  bool accepted = receive_squad_command(recipient, order, prior_reply, *this);
  publish(recipient);
  return accepted;
}
auto mission_herc_ai::broadcast_command(int16_t verb)->bool {
  if(!combat.player()) {
    return false;
  }
  squad_command order{
    .verb = verb,
    .issuer = *combat.player()
  };
  return broadcast_squad_command(members(order.issuer), order, *this,
                                 [&](size_t id, int prior){return send_command(id, order, prior);});
}
void mission_herc_ai::settings(int level) {
  if(level < 0 || level > 3) {
    throw std::runtime_error{"AI difficulty outside 0..3"};
  }
  difficulty = level;
}
auto mission_herc_ai::members(size_t id) const->std::span<size_t const> {
  return scene.groups.at(scene.actors.at(id).group).actors;
}
auto mission_herc_ai::health(size_t id) const->policy_health {
  policy_health result;
  if(auto h = combat.herc(id)) {
    result.table = &h->table;
    result.components = &h->health.components;
    result.weapon_count = h->weapons.size();
    result.mobility = h->profile().field(4);
    result.legs_damaged = h->health.leg_damage;
    result.legs_crippled = h->health.structural;
    for(auto const &w : h->weapons) {
      if(w.id == 29 && !w.destroyed) {
        result.targeting_damage = w.cached_damage;
      }
    }
  } else if(scene.actors.at(id).kind == actor_kind::structure) {
    result.armament = structures.at(scene.actors[id].type).armament;
  }
  return result;
}
void mission_herc_ai::pull(size_t id) {
  auto h = combat.herc(id);
  auto &p{policy(id)};
  p.radar_enabled = h->health.radar;
  p.radar_silence = h->impact.silence;
}
void mission_herc_ai::publish(size_t id) {
  auto h = combat.herc(id);
  auto &v{states[id]};
  auto &u{combat.unit(id)};
  h->health.radar = v.policy.radar_enabled;
  h->impact.silence = v.policy.radar_silence;
  u.active = h->health.radar;
  if(!u.player) {
    u.twist = v.torso->state.twist;
  }
  u.committed =
      v.policy.brain.index >= 0 && (descriptor(behaviour_family::herc, v.policy.brain.index).mask & 2);
  if(v.policy.changed) {
    h->power.changed = true;
  }
  v.policy.changed = false;
  if(auto walker = motion.walker(id)) {
    h->travel_speed = world_travel_speed(walker->state().speed, false);
  }
}
void mission_herc_ai::install(size_t id, herc_state state) {
  auto &v{states.at(id)};
  v.scratch = {};
  v.policy.brain.install(behaviour_family::herc, int16_t(state), jitter);
  auto h = combat.herc(id);
  h->health.state = state;
  combat.unit(id).committed = descriptor(behaviour_family::herc, int16_t(state)).mask & 2;
}
void mission_herc_ai::select(size_t id, int target) {
  if(combat.unit(id).target != target) {
    policy(id).changed = true;
  }
  combat.select_target(id, target);
}
void mission_herc_ai::initial(size_t id) {
  auto const &u{unit(id)};
  auto &p{policy(id)};
  auto h = combat.herc(id);
  if(u.leader_player && !u.player && p.standing == 4) {
    if(p.standing_target >= 0 && !unit(p.standing_target).destroyed) {
      ordered(id, p.standing_target);
      return;
    }
    p.standing = 0;
  }
  auto state = initial_herc_state(u.player, h->profile().field(78), u.leader_player, p.standing, u.order_verb,
                                  h->profile().field(32));
  if(state) {
    install(id, *state);
  }
  // Unsupported standing verbs install nothing and retain their target.
  if(u.leader_player && !u.player && p.standing && p.standing != 1 && p.standing != 2 && p.standing != 6) {
    return;
  }
  select(id, -1);
}
void mission_herc_ai::reassess(size_t id) {
  pull(id);
  reassess_herc(id, scene.random, *this);
  publish(id);
}
void mission_herc_ai::ordered(size_t id, int target) {
  select(id, target);
  if(unit(target).kind == combat_kind::herc) {
    policy(id).keep_target = true;
    reassess(id);
  } else {
    install(id, unit(target).kind == combat_kind::aircraft ? herc_state::attacking_flyer
                                                           : herc_state::attacking_base);
  }
}
auto mission_herc_ai::acquire(size_t id, int16_t mask, int16_t cone)->int {
  std::vector<combatant> objects;
  for(auto const &u : combat.ordered_units()) {
    if(!u.waiting) {
      objects.push_back(u);
    }
  }
  auto selected = combat.player() ? combat.unit(*combat.player()).target : -1;
  // The squad objective slot is supplied by cockpit orders; zero is its initial value.
  return acquire_target(objects, unit(id), mask, cone, scene.random, 0, selected).winner;
}
auto mission_herc_ai::goal(size_t id)->vec3<int32_t> {
  auto const &v{states[id]};
  if(v.policy.standing == 6) {
    return v.guard_target >= 0 ? unit(v.guard_target).position : v.destination;
  }
  return rules.order_position(scene.actors[id].group).value_or(scene.actors[id].position);
}
auto mission_herc_ai::defence(size_t id, vec3<int32_t> const &post)->int {
  auto const &a{unit(id)};
  int limit = a.order_group >= 0 || a.order_target >= 0 ? 90000 : 980000;
  int best{-1};
  int score{0};
  bool alive{false};
  auto selected = combat.player() ? unit(*combat.player()).target : -1;
  for(auto const &b : combat.ordered_units()) {
    if(b.waiting || b.kind != combat_kind::herc || b.immobile || !ai_targetable(a, b, 0, 0, selected)) {
      continue;
    }
    bool lives = !rules.out_of_action(b.id);
    if(!lives && alive) {
      continue;
    }
    int value = limit - ground_distance(b.position, post);
    if(value <= 0) {
      continue;
    }
    if(b.holders) {
      value /= b.holders + 1;
    }
    if(value > score || (lives && !alive)) {
      best = b.id;
      score = value;
      alive = lives;
    }
  }
  states[id].scratch.decision = 10000;
  return best;
}
void mission_herc_ai::contact(size_t id, int target) {
  combat.share(id, target);
}
void mission_herc_ai::reply(size_t id, int value) {
  if(!unit(id).destroyed) {
    events.emit({combat_event_kind::squad_reply, int(id), -1, value, unit(id).position});
  }
}
void mission_herc_ai::message(size_t id, int value) {
  if(!unit(id).destroyed) {
    events.emit({combat_event_kind::squad_message, int(id), -1, value, unit(id).position});
  }
}
void mission_herc_ai::orders_changed(size_t group) {
  for(auto id : scene.groups.at(group).actors) {
    if(combat.herc(id)) {
      policy(id).brain.countdown = 0;
    }
  }
}
void mission_herc_ai::handle(combat_event const &e) {
  if(e.actor < 0 || !combat.herc(e.actor)) {
    return;
  }
  size_t id = e.actor;
  auto &v{states[id]};
  switch(e.kind) {
  case combat_event_kind::sighted:
    {
    if(e.other < 0 || !combat.player()) {
      break;
    }
    auto target = size_t(e.other);
    if(unit(id).player) {
      reported_contacts.at(target) = true;
      break;
    }
    // Mech_AiEnemySighted (00412800) advances this shared timer on each
    // call-in, including contacts that will not produce a radio message.
    sighting_delay = countdown(sighting_delay, delta);
    auto const &enemy{combat.unit(target)};
    auto const &player{combat.unit(*combat.player())};
    auto has{[&](combatant const &observer){
      return std::ranges::find(observer.contacts, int(target)) != observer.contacts.end();
    }};
    if(enemy.kind == combat_kind::structure || unit(id).group != player.group ||
       reported_contacts[target] || enemy.radar || has(unit(id)) || has(player)) {
      break;
    }
    reported_contacts[target] = true;
    if(!sighting_delay) {
      message(id, 1);
      sighting_delay = 10000;
    }
    break;
  }
  case combat_event_kind::state_changed:
    // Damage can change shared fields during movement (including the death
    // branch clearing radar). Do not publish the pre-damage policy copy.
    pull(id);
    if(herc_state(e.value) == herc_state::in_limbo) {
      motion.place(id, combat.herc(id)->health.position);
    }
    install(id, herc_state(e.value));
    break;
  case combat_event_kind::taking_fire:
    if(e.other >= 0) {
      pull(id);
      react_to_fire(id, e.other, wrap_word(e.value), combat.player() ? int(*combat.player()) : -1,
                    scene.random, *this);
      publish(id);
    }
    break;
  case combat_event_kind::friendly_fire:
    if(!v.policy.complaint) {
      v.policy.complaint = 40000;
      message(id, 8);
    }
    break;
  case combat_event_kind::blocked:
    if(unit(id).target >= 0) {
      v.skirt_point = unit(unit(id).target).position;
      v.blocked = true;
    }
    break;
  case combat_event_kind::bump:
    v.bumped = true;
    break;
  default:
    break;
  }
}
auto mission_herc_ai::navigation(size_t id)->navigation_unit {
  auto const &a{scene.actors[id]};
  auto const &s{states[id]};
  navigation_unit n;
  n.position = a.position;
  n.heading = a.heading;
  n.pitch = a.pitch;
  n.roll = a.roll;
  n.destination = s.destination;
  n.standing = s.policy.standing;
  n.cruise = s.cruise;
  n.radar_setting = s.radar_order;
  n.scan_order = s.policy.force_radar;
  n.player = unit(id).player;
  n.radar = s.policy.radar_enabled;
  if(auto walker = motion.walker(id)) {
    n.speed = walker->state().speed;
  }
  return n;
}
void mission_herc_ai::drive(size_t id, steering_command const &command) {
  auto h = combat.herc(id);
  auto const &health{h->health};
  gait_context c;
  c.player = unit(id).player;
  c.immobile = health.immobile;
  c.legs_damaged = health.leg_damage;
  c.legs_crippled = health.structural;
  c.reactor_degraded = health.engine_damage;
  c.reactor_critical = health.engine_critical;
  c.collapsed = h->collapsed;
  c = motion.drive(id, command.turn, command.speed, delta, c, command.mode != 0);
  h->collapsed = c.collapsed;
  publish(id);
  combat.refresh();
}
void mission_herc_ai::centre(size_t id) {
  auto &v{states[id]};
  v.torso->centre(delta);
  combat.herc(id)->converge(0);
  publish(id);
}
void mission_herc_ai::radar_mode(size_t id) {
  auto &v{states[id]};
  v.policy.radar_enabled = unit(id).leader_player ? v.policy.force_radar : v.radar_order;
  publish(id);
}
void mission_herc_ai::route_step(size_t id) {
  auto g = scene.actors[id].group;
  auto next = rules.waypoint(g, rules.group(g).cursor + 1);
  if(!next) {
    drive(id, {});
    return;
  }
  auto n = navigation(id);
  bool arrived{false};
  auto command = steer_to_point(n, *next, arrived);
  drive(id, command);
  if(arrived) {
    rules.advance_route(g);
  }
}
void mission_herc_ai::formation_step(size_t id) {
  auto group = members(id);
  if(group.empty() || !combat.herc(group.front())) {
    drive(id, {});
    return;
  }
  drive(id, steer_formation(navigation(id), navigation(group.front()), rules.formation_offset(id)));
}
void mission_herc_ai::navigate_step(size_t id) {
  if(policy(id).standing) {
    auto n = navigation(id);
    bool arrived{false};
    drive(id, steer_to_point(n, n.destination, arrived));
  } else if(!members(id).empty() && members(id).front() == id) {
    route_step(id);
  } else {
    formation_step(id);
  }
  radar_mode(id);
  centre(id);
}
auto mission_herc_ai::tier(size_t id) const->int16_t {
  if(!combat.herc(id)) {
    return 0;
  }
  auto const &b{states[id].policy.brain};
  if(b.index < 0) {
    return 0;
  }
  auto flags = descriptor(b.family, b.index).mask;
  return flags & 32 ? 2 : flags & 16 ? 1 : 0;
}
auto mission_herc_ai::tactics(size_t id) const->tactical_unit {
  tactical_unit result;
  static_cast<combatant &>(result) = combat.unit(id);
  result.tier = tier(id);
  if(auto h = combat.herc(id)) {
    auto const &v{states[id]};
    result.standing = v.policy.standing;
    result.standing_target = v.policy.standing_target;
    result.required_tier = v.required_tier;
    result.recent_damage = h->impact.damage_total;
  } else if(scene.actors[id].kind == actor_kind::structure) {
    result.armament = structures.at(scene.actors[id].type).armament;
  }
  return result;
}
void mission_herc_ai::watch_step(size_t id) {
  auto &v{states[id]};
  v.scratch.decision = countdown_long(v.scratch.decision, delta);
  if(!v.scratch.decision) {
    v.scratch.watched = acquire(id, 0, 0);
    v.scratch.decision = 10000;
    v.policy.radar_enabled = v.scratch.watched >= 0 || v.radar_order;
  }
  if(v.scratch.watched >= 0) {
    aim(id, v.scratch.watched, combat_geometry(tactics(id), tactics(v.scratch.watched)).aspect);
  }
  publish(id);
}
auto mission_herc_ai::track(size_t id, vec3<int32_t> const &point)->vec2<int16_t> {
  auto h = combat.herc(id);
  auto const &rig{combat.model(id)};
  auto node = model_part_node(*rig.root, h->profile().field(10));
  auto camera = node >= 0 ? rig.pose->transforms().at(node) : model_transform{};
  int32_t range{0};
  auto error =
      states[id].torso->track(point, combat.world(id), camera, h->profile().field(100), delta, &range);
  h->converge(range);
  publish(id);
  return error;
}
void mission_herc_ai::aim(size_t id, int target, int16_t aspect) {
  if(target < 0) {
    return;
  }
  auto h = combat.herc(id);
  auto &v{states[id]};
  auto const &a{unit(id)};
  auto const &b{unit(target)};
  auto point = combat.target_point(target);
  if(b.kind == combat_kind::herc) {
    auto error = wrap_word(point_bearing(b.position, a.position) - a.heading);
    auto limit = h->profile().field(32);
    if(uint16_t(error + limit) >= uint16_t(2 * limit)) {
      centre(id);
      return;
    }
    auto d = combat_distance(a, b);
    if(v.policy.aim_component >= 0 && d >= 5000 && d < 20000) {
      point = combat.component_point(target, v.policy.aim_component);
    }
  } else if(b.kind == combat_kind::structure) {
    auto building = combat.structure(target);
    auto const &t{structures.at(scene.actors[target].type)};
    size_t first{0};
    while(first < building->parts.size() &&
          building->parts[first].damage >= t.components[first].maximum_damage) {
      ++first;
    }
    // With no live parts the original passes -1 and reads before its array.
    // Keep the bounded component lookup, which falls back to the building origin.
    point = combat.component_point(target, first);
  }
  auto distance = ground_distance(a.position, point);
  int slot = v.latched_weapon;
  if(slot < 0 || !weapon_ready(h->weapons.at(slot), combat.catalog.weapons.at(h->weapons[slot].id)) ||
     !weapon_in_range(combat.catalog.weapons.at(h->weapons[slot].id), distance)) {
    if(v.selection_suppressed) {
      slot = -1;
      v.selection_suppressed = false;
    } else {
      weapon_choice_context c;
      c.range = distance;
      c.locks = h->power.locks;
      c.fear = v.policy.fear;
      c.front_shield = combat.herc(target) ? combat.herc(target)->health.shields.front : 0;
      c.silence = v.policy.radar_silence;
      c.target_kind = int16_t(b.kind);
      c.radar = v.policy.radar_enabled;
      c.unarmed = a.unarmed;
      auto chosen =
          choose_weapon(h->weapons, combat.catalog.weapons, combat.catalog.projectiles, c, scene.random);
      slot = chosen.slot ? int(*chosen.slot) : -1;
      v.latched_weapon = -1;
      v.policy.radar_enabled = c.radar;
      if(!a.unarmed && c.unarmed) {
        unit(id).unarmed = true;
        rules.handle({combat_event_kind::defeat_action, int(id)});
        rules.defer_poll(1000);
      }
    }
  }
  if(slot < 0) {
    track(id, point);
    return;
  }
  auto const &w{h->weapons.at(slot)};
  auto const &p{combat.catalog.projectiles.at(w.projectile)};
  auto speed = target_speed ? target_speed(size_t(target))
                            : combat.herc(target) ? combat.herc(target)->travel_speed : 0;
  if(p.speed > 0 && speed) {
    point = offset(point, b.heading,
                   wrap_word(wrap_long(int64_t(wrap_word(distance >> 2)) * speed * 4) / p.speed));
  }
  if(a.side) {
    for(auto &x : point) {
      x = wrap_long(int64_t(x) +
                    scene.random.bounded(std::array<int16_t, 4>{1000, 800, 400, 200}.at(difficulty)));
    }
  }
  auto error = track(id, point);
  if(ammunition_kind(w, combat.catalog.projectiles) != 5 ||
     (uint16_t(error[0] + 1000) < 2000 && uint16_t(error[1] + 1000) < 2000)) {
    ordnance.fire(h->fire(slot, int(id), combat.world(id)));
    if(w.id == 6 || w.id == 22) {
      v.latched_weapon = slot;
    }
  }
  static_cast<void>(aspect);                                                   // The original choice always reads the front shield, for either aspect.
}
auto mission_herc_ai::flee(size_t id)->bool {
  auto &v{states[id]};
  auto &s{v.scratch};
  if(unit(id).target >= 0) {
    s.threat = unit(id).target;
    select(id, -1);
  }
  if(s.threat < 0) {
    return false;
  }
  auto g = combat_geometry(tactics(id), tactics(s.threat));
  if(g.absolute < 12288) {
    g.approach = -1;
    g.error = wrap_word(g.error - 32768);
  } else {
    s.flee_timer = countdown_long(s.flee_timer, delta);
    if(!s.flee_timer) {
      s.flee_timer = 4000;
      s.flee_left = scene.random.next() & 1;
    }
    g.approach = 1;
    g.error = wrap_word(g.error + (s.flee_left ? -24576 : 24576));
  }
  if(g.range > 10000000) {
    g.approach = g.absolute <= 16384 ? 1 : -1;
  }
  drive(id, {wrap_word(g.error >> 6), int16_t(g.approach > 0 ? 256 : -256), 0});
  s.flee_timer = (s.flee_timer & ~255) | (g.approach < 0 ? 255 : 0);
  aim(id, s.threat, g.aspect);
  return rules.out_of_action(s.threat);
}
auto mission_herc_ai::blocked_ray(size_t id) const->int16_t {
  auto target = combat.unit(id).target;
  if(target < 0) {
    return 0;
  }
  auto from = scene.actors[id].position;
  auto to = scene.actors[target].position;
  from[2] = wrap_long(int64_t(from[2]) + combat.unit(id).sight_height);
  to[2] = wrap_long(int64_t(to[2]) + combat.unit(target).sight_height);
  bool steep = scene.ground.ray(from, to, true).has_value();
  if(auto hit = motion.shape_hit(from, to); hit && hit->first != size_t(target)) {
    return 1;
  }
  return scene.ground.ray(from, to) ? (steep ? 1 : 2) : 0;
}
void mission_herc_ai::skirt(size_t id) {
  auto &v{states[id]};
  auto &s{v.scratch};
  if(!s.skirt_started) {
    s.skirt_started = true;
    s.skirt_left = wrap_word(point_bearing(v.skirt_point, unit(id).position) - unit(id).heading) < 0;
    s.skirt_timer = 5000;
    s.skirt_los = 1;
  }
  s.skirt_timer = countdown_long(s.skirt_timer, delta);
  if(!s.skirt_timer) {
    s.skirt_timer = 5000;
    s.skirt_los = blocked_ray(id);
    if(!s.skirt_los) {
      auto saved = s.skirt_saved;
      install(id, saved >= 0 ? herc_state(saved) : herc_state::deciding);
      v.blocked = false;
    } else {
      s.skirt_range = ground_distance(v.skirt_point, unit(id).position);
    }
  }
  auto point = v.skirt_point;
  if(s.skirt_los == 1) {
    point =
        offset(point, wrap_word(point_bearing(unit(id).position, point) + (s.skirt_left ? -16384 : 16384)),
               wrap_word(s.skirt_range));
  }
  drive(id, {wrap_word(wrap_word(point_bearing(point, unit(id).position) - unit(id).heading) >> 6), 256, 0});
  centre(id);
}
void mission_herc_ai::ram(size_t id) {
  auto &s{states[id].scratch};
  s.decision = countdown_long(s.decision, delta);
  if(!s.decision) {
    select(id, acquire(id, 6, 0));
    s.decision = 10000;
  }
  auto steer{[&]{
    auto const &a{unit(id)};
    drive(id, {wrap_word(wrap_word(point_bearing(unit(a.target).position, a.position) - a.heading) >> 8), 256,
               1});
  }};
  if(unit(id).target < 0) {
    drive(id, {0, 0, 1});
    return;
  }
  steer();
  if(s.ram_phase) {
    for(int i{0}; i < 2; ++i) {
      move(id);
      if(unit(id).target < 0) {
        return;
      }
      steer();
    }
  }
  s.ram_timer = countdown(s.ram_timer, delta);
  if(!s.ram_timer) {
    s.ram_timer = wrap_word((s.ram_phase ? 8000 : 3000) + scene.random.bounded(s.ram_phase ? 4000 : 1500));
    s.ram_phase = !s.ram_phase;
  }
}
void mission_herc_ai::move(size_t id) {
  if(!motion.walker(id)) {
    if(flying_move) {
      flying_move(id, delta);
    }
    return;
  }
  auto &v{states[id]};
  if(v.policy.brain.index == int16_t(herc_state::ramming)) {
    bool blocked = motion.ram_move(id, delta, difficulty);
    if(blocked || v.bumped) {
      combat.detonate_rammer(id);
    }
    v.bumped = false;
  } else {
    motion.move(id, delta, difficulty);
  }
  combat.refresh();
  publish(id);
}
auto mission_herc_ai::think(size_t id)->bool {
  auto &v{states[id]};
  auto &p{v.policy};
  auto state = herc_state(p.brain.index);
  if(state == herc_state::player || state == herc_state::player_fly) {
    rules.tick_player(id, delta);
    return false;                                                              // Controls follow separately, after every group.
  }
  switch(state) {
  case herc_state::patrolling:
  case herc_state::search_destroy:
    {
    auto standing = p.standing;
    navigate_step(id);
    select(id, -1);
    auto group = members(id);
    if(group.empty() ||
       (!v.fire_at_will && (state == herc_state::search_destroy || !standing) && group.front() != id)) {
      return false;
    }
    v.scratch.decision = countdown_long(v.scratch.decision, delta);
    if(v.scratch.decision) {
      return false;
    }
    v.scratch.decision = 10000;
    if(rules.out_of_action(id)) {
      select(id, acquire(id, 0, 0));
      if(unit(id).target >= 0) {
        p.aim_component = -1;
        install(id, herc_state::fleeing);
      }
      return false;
    }
    if(state == herc_state::patrolling && standing != 2 && (standing || unit(id).order_verb != 3)) {
      return false;
    }
    auto target = acquire(id, 1, 0);
    if(state == herc_state::search_destroy &&
       (target < 0 || !rules.is_order_target(scene.actors[id].group, target))) {
      return false;
    }
    select(id, target);
    if(target >= 0) {
      p.keep_target = true;
      reassess(id);
    }
    return false;
  }
  case herc_state::travelling:
  case herc_state::bulldog_travel:
    route_step(id);
    select(id, -1);
    watch_step(id);
    return false;
  case herc_state::following:
    if(auto target = rules.order_target(scene.actors[id].group); target >= 0) {
      if(combat_distance(unit(id), unit(target)) < 25000) {
        drive(id, {});
      } else {
        auto n = navigation(id);
        bool arrived{false};
        drive(id, steer_to_point(n, unit(target).position, arrived));
      }
    }
    select(id, -1);
    watch_step(id);
    return false;
  case herc_state::guarding:
    {
    auto post = goal(id);
    bool holds = !unit(id).leader_player || p.standing;
    select(id, -1);
    int target{-1};
    if(holds || v.fire_at_will) {
      v.scratch.decision = countdown_long(v.scratch.decision, delta);
      if(!v.scratch.decision) {
        target = p.standing == 4 && p.standing_target >= 0 ? p.standing_target : defence(id, post);
      }
    }
    if(target < 0) {
      if(!holds) {
        formation_step(id);
        radar_mode(id);
        centre(id);
        return false;
      }
      centre(id);
      radar_mode(id);
      auto range = ground_distance(unit(id).position, post);
      if(range > 30000) {
        auto n = navigation(id);
        bool arrived{false};
        drive(id, steer_to_point(n, post, arrived));
      } else {
        auto error = wrap_word(point_bearing(post, unit(id).position) - unit(id).heading - 32768);
        drive(id, {wrap_word(error >> 6), int16_t(range >= 10000 ? 0 : 256), 0});
      }
      return false;
    }
    select(id, target);
    if(rules.out_of_action(id)) {
      p.aim_component = -1;
      install(id, herc_state::fleeing);
      return false;
    }
    install(id, herc_state::driving_off);
    select_aim_component(id, scene.random, *this);
    if(!unit(id).leader_player || p.force_radar) {
      p.radar_enabled = true;
    }
    publish(id);
    return false;
  }
  case herc_state::attacking:
  case herc_state::flanking:
  case herc_state::facing_off:
  case herc_state::attacking_base:
  case herc_state::driving_off:
  case herc_state::attacking_flyer:
    {
    if(v.blocked && state != herc_state::attacking_flyer) {
      auto old = p.brain.index;
      install(id, herc_state::skirting);
      v.scratch.skirt_saved = old;
      v.scratch.skirt_range =
          fast_distance({v.skirt_point[0] - unit(id).position[0], v.skirt_point[1] - unit(id).position[1],
                         v.skirt_point[2] - unit(id).position[2]});
      return false;
    }
    auto target = unit(id).target;
    if(target < 0) {
      return false;
    }
    auto tactic = state == herc_state::attacking ? combat_tactic::attacking
                  : state == herc_state::flanking ? combat_tactic::flanking
                  : state == herc_state::facing_off ? combat_tactic::facing_off
                  : state == herc_state::attacking_base ? combat_tactic::attacking_base
                  : state == herc_state::driving_off ? combat_tactic::driving_off
                                                        : combat_tactic::attacking_flyer;
    auto a = tactics(id);
    auto b = tactics(target);
    auto result = think_combat(tactic, a, b, v.scratch.tactics, delta);
    drive(id, result.movement);
    aim(id, target, result.aim_aspect);
    // A hit can destroy the target during aim(), and firing can leave this
    // HERC unarmed. The original tests completion after both calls.
    a = tactics(id);
    auto done = finish_combat(tactic, a, tactics(target), result.after.range);
    p.standing = a.standing;
    return done;
  }
  case herc_state::fleeing:
    return flee(id);
  case herc_state::skirting:
    skirt(id);
    return false;
  case herc_state::ramming:
    ram(id);
    return false;
  case herc_state::sleeping:
    select(id, -1);
    drive(id, {});
    radar_mode(id);
    return false;
  case herc_state::dead:
  case herc_state::disabled:
    drive(id, {});
    return false;
  default:
    return false;
  }
}
void mission_herc_ai::tick(size_t id, int16_t step) {
  if(!combat.herc(id) || scene.actors.at(id).waiting) {
    return;
  }
  delta = step;
  pull(id);
  struct driver : behaviour_driver {
    mission_herc_ai &owner;
    size_t id;
    driver(mission_herc_ai &o, size_t i)
      : owner{o},
        id{i} {}
    void reassess(behaviour &b) override {
      if((b.index >= 3 && b.index <= 7) || b.index == int16_t(herc_state::fleeing)) {
        owner.reassess(id);
      } else {
        owner.initial(id);
      }
    }
    void move(behaviour &) override {
      owner.move(id);
    }
    auto think(behaviour &)->bool override {
      return owner.think(id);
    }
  } d{*this, id};
  auto &v{states[id]};
  tick_behaviour(v.policy.brain, v.suppress_think, delta, d);
  publish(id);
}
void mission_herc_ai::systems(size_t id, int16_t step) {
  auto h = combat.herc(id);
  if(!h) {
    return;
  }
  auto &v{states[id]};
  pull(id);
  tick_herc_policy(v.policy, step);
  v.damage_window = countdown(v.damage_window, step);
  if(!v.damage_window) {
    v.damage_window = 4000;
    h->impact.damage_total = 0;
  }
  publish(id);
}
} // namespace earthsiege2

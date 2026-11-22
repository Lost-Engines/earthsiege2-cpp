// Group/order/deployment semantics adapted from Herculan's MIT-licensed research,
// with the original per-frame order and counter writes retained.
#include "mission_rules.h"
#include <algorithm>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
namespace {
auto delta(vec3<int32_t> const &a, vec3<int32_t> const &b)->vec3<int32_t> {
  return {wrap_long(int64_t(a[0]) - b[0]), wrap_long(int64_t(a[1]) - b[1]), wrap_long(int64_t(a[2]) - b[2])};
}
} // anonymous namespace
mission_rules::mission_rules(resource_store const &resources, mission_script const &script,
                             mission_scene &scene, mission_combat &combat, mission_motion &motion,
                             std::span<int16_t, 1000> counters, mission_rule_events &events)
    : script{script},
      scene{scene},
      combat{combat},
      motion{motion},
      flags{counters},
      events{events},
      actions(script.table(mission_block::actions).size()),
      group_states(scene.groups.size()),
      objective_states(script.table(mission_block::objectives).size()),
      herc_formations{read_mobile_formations(resources.read("dat/mforms.dat"), false)},
      flyer_formations{read_mobile_formations(resources.read("dat/fforms.dat"), true)},
      base_formations{read_base_formations(resources.read("dat/bforms.dat"))} {
  for(auto const &t : script.table(mission_block::timers)) {
    timers.push_back(wrap_long(int64_t(t.at(1)) * 2048));
  }
  for(size_t i{0}; i < 3; ++i) {
    rosters[i].resize(
        script.table(std::array{mission_block::hercs, mission_block::flyers, mission_block::bases}[i]).size(),
        -1);
  }
  for(size_t i{0}; i < scene.actors.size(); ++i) {
    auto const &a{scene.actors[i]};
    if(a.group != 0) {
      rosters.at(size_t(a.kind)).at(a.roster) = int(i);
    }
  }
  if(!scene.groups.empty()) {
    // DBSim_LoadScriptDat assigns the squad after the authored HERC roster.
    // Group zero's source member refs are aliases for those squad entries.
    // Objectives and orders use this same map as Mission_ResolveRefByKind.
    auto const first_squad = rosters[0].size();
    auto const &squad{scene.groups.front().actors};
    rosters[0].resize(first_squad + squad.size(), -1);
    auto const &source{script.table(mission_block::groups).front()};
    for(size_t slot{0}; slot < 20; ++slot) {
      auto ref = source.at(25 + slot);
      if(ref >= 0 && size_t(ref) < first_squad) {
        rosters[0][ref] = slot < squad.size() ? int(squad[slot]) : -1;
      }
    }
    for(size_t slot{0}; slot < squad.size(); ++slot) {
      rosters[0][first_squad + slot] = int(squad[slot]);
    }
  }
  for(auto const &record : script.table(mission_block::routes)) {
    std::vector<vec3<int32_t>> points;
    for(auto ref : record) {
      points.push_back(script.point(ref));
    }
    routes.push_back(std::move(points));
  }
  for(size_t i{0}; i < script.table(mission_block::points).size(); ++i) {
    auto p = script.point(i);
    min_x = std::min(min_x, p[0]);
    min_y = std::min(min_y, p[1]);
    max_x = std::max(max_x, p[0]);
    max_y = std::max(max_y, p[1]);
  }
  for(size_t i{0}; i < scene.actors.size(); ++i) {
    combat.unit(i).action = action_for(i, false) >= 0;
    combat.unit(i).defeat_action = action_for(i, true) >= 0;
  }
  for(size_t i{0}; i < scene.groups.size(); ++i) {
    refresh_orders(i);
  }
}
auto mission_rules::actor(int kind, int ref) const->int {
  return kind >= 1 && kind <= 3 && ref >= 0 && size_t(ref) < rosters[kind - 1].size() ? rosters[kind - 1][ref]
                                                                                      : -1;
}
auto mission_rules::actor_record(size_t id) const->mission_record const * {
  auto const &a{scene.actors.at(id)};
  // Squadron members are constructed separately from the three mission rosters.
  if(a.kind == actor_kind::herc &&
     std::ranges::find(scene.groups.front().actors, id) != scene.groups.front().actors.end()) {
    return nullptr;
  }
  return &script
              .table(std::array{mission_block::hercs, mission_block::flyers,
                                mission_block::bases}[size_t(a.kind)])
              .at(a.roster);
}
auto mission_rules::action_for(size_t id, bool defeat) const->int {
  auto r = actor_record(id);
  if(!r) {
    return -1;
  }
  return r->at(std::array<size_t, 3>{64, 43, 23}[size_t(scene.actors[id].kind)] + int(defeat));
}
auto mission_rules::order(size_t g) const->mission_record const * {
  auto ref = scene.groups.at(g).orders.at(group_states.at(g).order);
  return ref < 0 ? nullptr : &script.table(mission_block::orders).at(ref);
}
auto mission_rules::order_target(size_t g) const->int {
  auto r = order(g);
  if(!r) {
    return -1;
  }
  if(r->at(4) == 0) {
    auto ref = r->at(5);
    if(ref < 0 || size_t(ref) >= scene.groups.size() || scene.groups[ref].actors.empty()) {
      return -1;
    }
    return int(scene.groups[ref].actors.front());
  }
  return actor(r->at(4), r->at(5));
}
auto mission_rules::is_order_target(size_t g, size_t id) const->bool {
  auto r = order(g);
  if(!r) {
    return false;
  }
  return r->at(4) == 0 ? scene.actors.at(id).group == r->at(5) : actor(r->at(4), r->at(5)) == int(id);
}
auto mission_rules::order_position(size_t g) const->std::optional<vec3<int32_t>> {
  auto id = order_target(g);
  return id >= 0 ? scene.actors[id].position : waypoint(g, 0);
}
auto mission_rules::route(size_t g) const->std::span<vec3<int32_t> const> {
  auto ref = scene.groups.at(g).route;
  return ref >= 0 ? std::span<vec3<int32_t> const>{routes.at(ref)} : std::span<vec3<int32_t> const>{};
}
auto mission_rules::waypoint(size_t g, int index) const->std::optional<vec3<int32_t>> {
  auto points = route(g);
  return index >= 0 && size_t(index) < points.size() ? std::optional{points[index]} : std::nullopt;
}
void mission_rules::advance_route(size_t g) {
  if(scene.groups.at(g).route < 0) {
    return;
  }
  auto &cursor{group_states.at(g).cursor};
  cursor = wrap_word(cursor + 1);
  auto const &refs{script.table(mission_block::routes).at(scene.groups.at(g).route)};
  if(refs.size() > 1 && size_t(cursor) == refs.size() - 1 && refs.front() == refs.back()) {
    cursor = 0;
  }
}
auto mission_rules::route_completed(size_t g, int ref) const->bool {
  if(ref < 0) {
    return false;
  }
  auto const &orders{scene.groups.at(g).orders};
  for(size_t i{0}; i < orders.size(); ++i) {
    if(orders[i] >= 0 && script.table(mission_block::orders).at(orders[i]).at(3) == ref) {
      return group_states[g].completed[i];
    }
  }
  return false;
}
auto mission_rules::formation_offset(size_t id) const->vec3<int32_t> {
  auto const &a{scene.actors.at(id)};
  auto const &g{scene.groups.at(a.group)};
  if(!a.slot || g.formation < 0) {
    return {};
  }
  if(a.kind == actor_kind::structure) {
    auto const &member{base_formations.at(g.formation).members.at(a.slot - 1)};
    return {member.x, member.y, 0};
  }
  return (a.kind == actor_kind::flyer ? flyer_formations : herc_formations).at(g.formation).at(a.slot - 1);
}
auto mission_rules::neutralised(size_t id) const->bool {
  auto const &u{combat.unit(id)};
  return u.destroyed || (u.kind == combat_kind::herc && u.immobile);
}
auto mission_rules::out_of_action(size_t id) const->bool {
  return neutralised(id) || combat.unit(id).unarmed;
}
auto mission_rules::group_condition(size_t g) const->int {
  auto const &members{scene.groups.at(g).actors};
  if(members.empty()) {
    return 0;
  }
  int lost{0};
  int damage{0};
  for(auto id : members) {
    lost += neutralised(id);
    damage += combat.overall_damage(id);
  }
  if(lost == int(members.size())) {
    return 4;
  }
  int average = damage / int(members.size());
  int fraction = (lost << 10) / int(members.size());
  if(fraction >= 650 || average >= 193) return 3;
  if(fraction >= 250 || average >= 129) return 2;
  if(average >= 51) return 1;
  return 0;
}
auto mission_rules::subject_condition(size_t g) const->int {
  auto r = order(g);
  if(!r) {
    return 0;
  }
  if(r->at(4) == 0) {
    return r->at(5) >= 0 ? group_condition(r->at(5)) : 0;
  }
  auto id = actor(r->at(4), r->at(5));
  if(id < 0) {
    return 0;
  }
  auto const &u{combat.unit(id)};
  if(u.destroyed || (u.kind == combat_kind::herc && u.collapsed)) {
    return 4;
  }
  int damage = combat.overall_damage(id);
  return damage < 50 ? 0 : damage < 128 ? 1 : damage < 192 ? 2 : 3;
}
auto mission_rules::order_complete(size_t g) const->bool {
  auto r = order(g);
  if(!r) {
    return false;
  }
  switch(r->at(0)) {
  case 0:
    return subject_condition(g) == 4;
  case 2:
    {
    auto subject_group = r->at(4) == 0 ? r->at(5) : -1;
    auto subject_actor = actor(r->at(4), r->at(5));
    if(subject_group < 0 && subject_actor < 0) {
      return false;
    }
    if(subject_condition(g) == 4) {
      return true;
    }
    for(size_t i{0}; i < scene.groups.size(); ++i) {
      if(i == g || scene.groups[i].side == scene.groups[g].side) {
        continue;
      }
      auto other = order(i);
      if(!other) {
        continue;
      }
      auto other_group = other->at(4) == 0 ? other->at(5) : -1;
      auto other_actor = actor(other->at(4), other->at(5));
      if(other_group == subject_group && other_actor == subject_actor &&
         std::ranges::any_of(scene.groups[i].actors, [&](auto id){
           return !out_of_action(id);
         })) {
        return false;
      }
    }
    return true;
  }
  case 3:
  case 5:
  case 6:
    return !waypoint(g, group_states[g].cursor + 1);
  default:
    return false;
  }
}
void mission_rules::refresh_orders(size_t g) {
  auto r = order(g);
  for(auto id : scene.groups.at(g).actors) {
    // Shared roster entries retain their last attached group.
    if(scene.actors[id].group != int(g)) {
      continue;
    }
    auto &u{combat.unit(id)};
    u.order_verb = r ? r->at(0) : 11;
    u.order_kind = r ? r->at(4) : -1;
    u.order_group = r && r->at(4) == 0 ? r->at(5) : -1;
    u.order_target = r ? actor(r->at(4), r->at(5)) : -1;
    u.resolved_order_target = order_target(g);
  }
}
void mission_rules::tick_orders(size_t g) {
  auto r = order(g);
  if(!r) {
    return;
  }
  auto &s{group_states.at(g)};
  bool advance{false};
  if(order_complete(g)) {
    s.completed.at(s.order) = true;
    advance = true;
  } else if(activated(r->at(6))) {
    advance = true;
  }
  if(advance && s.order + 1 < 10 && scene.groups.at(g).orders[s.order + 1] >= 0) {
    ++s.order;
    refresh_orders(g);
    events.order_changed(g);
  }
}
auto mission_rules::clear_of_threats(size_t id) const->bool {
  auto const &self{combat.unit(id)};
  if(self.group < 0) {
    return true;
  }
  bool squad = combat.player() && self.group == combat.unit(*combat.player()).group;
  for(size_t other{0}; other < scene.actors.size(); ++other) {
    auto const &b{combat.unit(other)};
    if(b.waiting || b.side == self.side || b.group < 0 || out_of_action(other)) {
      continue;
    }
    bool knows = known_contact(b, self);
    if(!squad && is_order_target(b.group, id) &&
       (waypoint(b.group, group_states[b.group].cursor + 1) || knows)) {
      return false;
    }
    if(knows && combat_distance(self, b) < (b.target == int(id) ? 100000 : 80000)) {
      return false;
    }
  }
  return true;
}
auto mission_rules::group_clear(size_t g) const->bool {
  if(group_condition(g) >= (scene.groups.at(g).side == 1 ? 4 : 3)) {
    return false;
  }
  for(auto id : scene.groups[g].actors) {
    if(!combat.unit(id).destroyed && !clear_of_threats(id)) {
      return false;
    }
  }
  return true;
}
auto mission_rules::objective(mission_record const &r) const->std::optional<bool> {
  bool is_group = r.at(2) == 0;
  int id = actor(r[2], r.at(3));
  int g = is_group ? r.at(3) : id >= 0 ? scene.actors[id].group : -1;
  bool valid_group = g >= 0 && size_t(g) < scene.groups.size();
  auto engaged{[&]{
    return is_group ? valid_group && std::ranges::any_of(scene.groups[g].actors,
                                                         [&](auto m){return combat.unit(m).engaged;})
                    : id >= 0 && combat.unit(id).engaged;
  }};
  switch(r.at(1)) {
  case 0:
    return valid_group && route_completed(g, r.at(5));
  case 1:
    return is_group ? valid_group && group_condition(g) >= (scene.groups[g].side == 1 ? 4 : 3)
                    : id >= 0 && neutralised(id);
  case 2:
    return is_group ? valid_group && group_clear(g) : id >= 0 && clear_of_threats(id);
  case 3:
  case 4:
    return player_objectives.datalink_complete;
  case 6:
    return engaged();
  case 7:
    return is_group ? valid_group && std::ranges::all_of(scene.groups[g].actors,
                                                         [&](auto m){
                                                           return combat.unit(m).unarmed;
                                                         })
                    : id >= 0 && combat.unit(id).unarmed;
  case 8:
    return is_group ? !engaged() : id >= 0 && !combat.unit(id).engaged;
  case 9:
  case 10:
    return !player_objectives.datalink_complete;
  default:
    return {};
  }
}
void mission_rules::tick_player(size_t id, int16_t step) {
  auto const &self{combat.unit(id)};
  auto g = size_t(scene.actors.at(id).group);
  if(scene.groups[g].actors.empty() || scene.groups[g].actors.front() != id) {
    return;
  }
  auto cursor = group_states[g].cursor;
  player_objective_input input;
  input.position = self.position;
  input.heading = self.heading;
  input.twist = self.twist;
  input.kind = script.header[3];
  input.waypoint = waypoint(g, int(cursor) + 1);
  auto route_id = scene.groups[g].route;
  if(route_id >= 0) {
    auto const &refs{script.table(mission_block::routes).at(route_id)};
    input.closing_route =
        int(cursor) + 1 == int(refs.size()) - 1 && refs.size() > 1 && refs.front() == refs.back();
  }
  if(input.kind == 0) {
    input.selected_order_target = self.target >= 0 && is_order_target(g, self.target);
  }
  if(input.kind == 5) {
    input.goal = order_position(g).value_or(self.position);
  }
  if(input.kind == 3 || input.kind == 7) {
    auto target = order_target(g);
    if(target >= 0) {
      auto const &other{combat.unit(target)};
      input.subject = other.position;
      input.subject_dead = other.destroyed;
      input.subject_waiting = other.waiting;
    }
  }
  auto result = tick_player_objectives(player_objectives, input, step);
  if(result.advance_route) {
    advance_route(g);
  }
  for(auto message : result.messages) {
    events.mission_message(message, false);
  }
}
auto mission_rules::outside_box(size_t id, int margin) const->bool {
  if(max_x < min_x || max_y < min_y) {
    return false;
  }
  auto const &p{scene.actors.at(id).position};
  return !(int64_t(min_x) - margin < p[0] && p[0] < int64_t(max_x) + margin &&
           int64_t(min_y) - margin < p[1] && p[1] < int64_t(max_y) + margin);
}
auto mission_rules::activated(int action) const->bool {
  return action >= 0 && actions.at(action).activated;
}
void mission_rules::activate(int action) {
  if(action < 0) {
    return;
  }
  activate_mission_action(script.table(mission_block::actions).at(action), actions.at(action).activated,
                          flags, [&](int id){events.mission_message(id, true);});
}
void mission_rules::handle(combat_event const &e) {
  if(e.actor < 0) {
    return;
  }
  size_t id = e.actor;
  if(e.kind == combat_event_kind::engagement) {
    if(!combat.unit(id).action_held) {
      activate(action_for(id, false));
    }
  } else if(e.kind == combat_event_kind::defeat_action) {
    activate(action_for(id, true));
  } else if(e.kind == combat_event_kind::report) {
    combat.refresh();
    auto g = scene.actors.at(id).group;
    if(g >= 0 &&
       std::ranges::all_of(scene.groups.at(g).actors, [&](auto m){return m == id || neutralised(m);})) {
      auto const &r{script.table(mission_block::groups).at(g)};
      update_mission_counters(flags, std::span{r}.subspan(57, 10), std::span{r}.subspan(67, 10),
                              counter_source::out_of_action);
    }
    if(auto r = actor_record(id)) {
      size_t offset = std::array<size_t, 3>{33, 23, 3}[size_t(scene.actors[id].kind)];
      update_mission_counters(flags, std::span{*r}.subspan(offset, 10),
                              std::span{*r}.subspan(offset + 10, 10), counter_source::out_of_action);
    }
  }
}
void mission_rules::tick_timers(int16_t delta) {
  auto const &records{script.table(mission_block::timers)};
  for(size_t i{0}; i < records.size(); ++i) {
    auto const &r{records[i]};
    if(r[0] >= 0 && !activated(r[0])) {
      continue;
    }
    timers[i] = wrap_long(int64_t(timers[i]) - delta);
    if(timers[i] > 0) {
      continue;
    }
    timers[i] = 0;
    for(size_t j{2}; j < 12; ++j) {
      activate(r.at(j));
    }
    timers[i] = 30000 * 2048;
  }
}
auto mission_rules::trigger(size_t id, vec3<int32_t> const &point)->bool {
  if(activated(int(id))) {
    return true;
  }
  auto const &a{script.table(mission_block::actions).at(id)};
  for(size_t i{2}; i < 10 && a.at(i) >= 0; ++i) {
    if(mission_area_contains(script, script.table(mission_block::areas).at(a[i]), point)) {
      activate(int(id));
      return true;
    }
  }
  return false;
}
auto mission_rules::trigger_group(size_t id, size_t g)->bool {
  for(auto m : scene.groups.at(g).actors) {
    if(trigger(id, scene.actors[m].position)) {
      return true;
    }
  }
  return false;
}
void mission_rules::tick_actions() {
  auto const &records{script.table(mission_block::actions)};
  for(size_t i{0}; i < records.size(); ++i) {
    auto const &a{records[i]};
    auto type = a.at(0);
    if(type == 0) {
      if(auto p = combat.player()) {
        trigger(i, scene.actors[*p].position);
      }
    } else if(type == 1) {
      if(auto p = combat.player()) {
        trigger_group(i, scene.actors[*p].group);
      }
    } else if(type >= 2 && type <= 6) {
      for(size_t g{0}; g < scene.groups.size(); ++g) {
        auto const &group{scene.groups[g]};
        bool match = type <= 3 ? group.side == type - 2 : int(group.kind) == type - 4;
        if(match && group.deployment < 0 && trigger_group(i, g)) {
          break;
        }
      }
    } else if(type >= 7 && type <= 9) {
      auto id = actor(type - 6, a.at(36));
      if(id >= 0) {
        trigger(i, scene.actors[id].position);
      }
    } else if(type == 10 && a.at(36) >= 0) {
      trigger_group(i, a[36]);
    }
  }
}
auto mission_rules::deployment_point(int32_t distance, int16_t bearing, bool avoid) const->vec3<int32_t> {
  auto p = combat.player();
  auto origin = p ? scene.actors[*p].position : vec3<int32_t>{};
  int heading = (p ? scene.actors[*p].heading : 0) + bearing;
  int cosine = model_cosine(heading);
  int sine = model_cosine(heading - 16384);
  auto bodies = combat.snapshot();
  // Retail retries forever if this ray leaves the north/south edge. Report that
  // failure instead of hanging the host. Ordinary searches retain its exact order.
  for(int step{0}; step < 4096; ++step) {
    int reach = distance + step * 2000;
    vec3<int32_t> point{wrap_long(int64_t(origin[0]) + ((-int64_t(reach) * sine + 8192) >> 14)),
                        wrap_long(int64_t(origin[1]) + ((int64_t(reach) * cosine + 8192) >> 14)), origin[2]};
    if(avoid && std::ranges::any_of(bodies, [&](auto const &b){
      return !b.waiting && b.radius && fast_distance(delta(point, b.position)) < b.radius + 5000;
    })) {
      continue;
    }
    if(motion.blocked_by_structure(point) || scene.ground.blocks_movement_at(point[0], point[1])) {
      continue;
    }
    return point;
  }
  throw std::runtime_error{"reinforcement search found no walkable point after 4096 probes"};
}
void mission_rules::place_group(size_t g, vec3<int32_t> const &point, int16_t heading) {
  auto const &members{scene.groups.at(g).actors};
  if(members.empty()) {
    return;
  }
  motion.place(members.front(), point, heading);
  auto frame = rotation_transform({0, 0, heading});
  frame.translation = point;
  for(size_t i{1}; i < members.size(); ++i) {
    motion.place(members[i], transform_point(formation_offset(members[i]), frame));
  }
  combat.refresh();
}
void mission_rules::land_group(size_t g, vec3<int32_t> const &point) {
  auto const &members{scene.groups.at(g).actors};
  if(!members.empty()) {
    motion.place(members.front(), point);
  }
  deploy(g);
}
void mission_rules::deploy(size_t g) {
  scene.groups.at(g).deployment = -1;
  for(auto &a : scene.actors) {
    a.waiting = scene.groups.at(a.group).deployment >= 0;
  }
  combat.refresh();
}
void mission_rules::tick_deployment(size_t g) {
  auto ref = scene.groups.at(g).deployment;
  if(!activated(ref)) {
    return;
  }
  auto verb = script.table(mission_block::actions).at(ref).at(1);
  if(verb == 2 || verb == 3) {
    if(group_states.at(g).pod_launched) {
      return;
    }
    group_states[g].pod_launched = true;
    auto bearing = wrap_word(verb == 2 ? 0x4000 - (scene.random.next() & 0x7fff)
                                       : 0x1000 - (scene.random.next() & 0x1fff));
    events.launch_drop_pod(g, deployment_point(150000, bearing, false));
    return;
  }
  if(verb == 4 || verb == 5) {
    auto bearing = wrap_word(verb == 4 ? -0x7000 - (scene.random.next() & 0x1fff)
                                       : 0x2000 - (scene.random.next() & 0x3fff));
    place_group(g, deployment_point(verb == 4 ? 90000 : 150000, bearing, true), wrap_word(bearing - 32768));
  }
  deploy(g);
}
auto mission_rules::evaluate_objectives()->objective_result {
  combat.refresh();
  auto result = evaluate_mission_objectives(
      script.table(mission_block::objectives), objective_states, flags,
      [&](auto const &r){return objective(r);},
      combat.player() ? clear_of_threats(*combat.player()) : true);
  first_outstanding = result.outstanding;
  return result;
}
auto mission_rules::evaluate(int16_t delta, bool quiet)->int16_t {
  if(!quiet && (message_lockout = countdown(message_lockout, delta))) {
    message_lockout = countdown(message_lockout, delta);
    return held_status;
  }
  combat.refresh();
  int16_t result;
  auto p = combat.player();
  if(p && combat.unit(*p).destroyed) {
    result = 2;
  } else if(p && combat.unit(*p).immobile) {
    result = 3;
  } else if(p && !quiet && outside_box(*p, 110000)) {
    result = 8;
  } else if(p && !quiet && outside_box(*p)) {
    result = 7;
  } else {
    result = evaluate_objectives().status;
  }
  current_status = result;
  if(quiet) {
    return result;
  }
  if(held_status != -1) {
    announced_status = result;
    held_status = -1;
  }
  int message = result == announced_status ? -1
                : result == 6 ? 0x16
                : result == 7 ? 0x1e
                : result == 8 ? 0x20
                : result == 9 ? 0x17
                                           : -1;
  if(message < 0) {
    announced_status = result;
    return result;
  }
  events.mission_message(message, false);
  message_lockout = 500;
  held_status = announced_status;
  return announced_status;
}
auto mission_rules::poll(int16_t delta)->int16_t {
  alert_delay = countdown(alert_delay, delta);
  poll_interval = countdown(poll_interval, delta);
  if(poll_interval && (!combat.player() || !outside_box(*combat.player()))) {
    return -1;
  }
  auto result = evaluate(delta);
  bool raises = result == 2 || result == 3 || result == 6 || result == 7 || result == 8 || result == 9;
  if(!raises || result == alert_status) {
    poll_interval = 10000;
    return -1;
  }
  if(!alert_armed) {
    alert_armed = true;
    alert_delay = 10000;
  }
  if(alert_delay && result != 2) {
    poll_interval = 10000;
    return -1;
  }
  alert_status = result;
  return result;
}
auto mission_rules::query()->int16_t {
  alert_status = evaluate(0, true);
  alert_armed = false;
  return alert_status;
}
void mission_rules::defer_poll(int16_t minimum) {
  poll_interval = std::max(poll_interval, minimum);
}
} // namespace earthsiege2

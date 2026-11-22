#include "mission_runtime.h"
#include <algorithm>
#include <ranges>
#include <utility>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
mission_runtime::mission_runtime(resource_store const &r, mission_script const &script, mission_scene &s,
                                 std::span<model_rig const> rigs, std::span<squad_member const> squad,
                                 std::span<int16_t const, 1000> counters,
                                 std::function<model_rig(size_t)> replace)
    : scene{s}, structures{read_structure_types(r.read("dat/bases.dat"))} {
  std::ranges::copy(counters, flags.begin());
  // DBSim_LoadScriptDat clears the per-sortie counters after reading mission.var.
  flags[10] = flags[20] = 0;
  std::fill(flags.begin() + 21, flags.begin() + 43, int16_t{});
  combat_ = std::make_unique<mission_combat>(
      r, s, rigs, squad, static_cast<combat_events &>(*this),
      [this, replace](size_t id){
        auto rig = replace(id);
        if(motion_) {
          motion_->replace_rig(id, rig);
        }
        return rig;
      },
      false);
  if(!combat_->player()) {
    throw std::runtime_error{"a live mission requires a player squad"};
  }
  effects_ = std::make_unique<mission_effects>(r, s, *combat_, static_cast<combat_events &>(*this),
                                               script.header[0] == 4);
  combat_->initialize_conditions(squad);
  motion_ = std::make_unique<mission_motion>(r, s, rigs, *combat_);
  for(auto const &unit : combat_->ordered_units()) {
    if(auto h = combat_->herc(unit.id)) {
      auto &shadows = motion_->feet(unit.id).shadows;
      for(size_t i = 0; i < shadows.size(); ++i) {
        shadows[i].present = h->health.shadows[i];
      }
    }
  }
  rules_ = std::make_unique<mission_rules>(r, script, s, *combat_, *motion_, flags,
                                           static_cast<mission_rule_events &>(*this));
  ordnance_ = std::make_unique<mission_ordnance>(r, s, *combat_, static_cast<combat_events &>(*this));
  buildings_ = std::make_unique<mission_structures>(r, s, *combat_, *motion_, *rules_, *ordnance_);
  pods_ = std::make_unique<mission_drop_pods>(r, s, *combat_, *rules_, static_cast<combat_events &>(*this));
  hercs_ = std::make_unique<mission_herc_ai>(r, script, s, *combat_, *motion_, *rules_, *ordnance_,
                                             static_cast<combat_events &>(*this));
  aircraft_ = std::make_unique<mission_aircraft>(r, s, *combat_, *rules_, *ordnance_,
                                                 static_cast<combat_events &>(*this), hercs_->state_jitter());
  effects_->carrier_velocity = [this](size_t id){
    auto &v = aircraft_->state(id);
    return v.flight ? v.flight->state().world : vec3<int32_t>{};
  };
  hercs_->target_speed = buildings_->target_speed = [this](size_t id){
    auto &v = aircraft_->state(id);
    // Flyer_GetSpeed reads the immutable chassis speed, not its current
    // flight velocity. HERC and Razor accessors use their live speed fields.
    if(scene.actors[id].kind == actor_kind::flyer) {
      return wrap_word(fixed_multiply(1000, v.controls.nominal, 10));
    }
    if(v.flight) {
      return wrap_word(v.flight->state().body[1]);
    }
    auto w = motion_->walker(id);
    return w ? world_travel_speed(w->state().speed, false) : int16_t{};
  };
  hercs_->flying_move = [this](size_t id, int16_t dt){ aircraft_->move(id, dt); };
  pilot_ = std::make_unique<mission_pilot>(s, *motion_, player(), rigs[player()], *combat_->herc(player()));
  for(auto const &u : combat_->ordered_units()) {
    auto kind = s.actors[u.id].kind;
    if(kind == actor_kind::structure) {
      pools[0].push_back(u.id);
    } else if(kind == actor_kind::herc) {
      pools[1].push_back(u.id);
    }
  }
  view();
  player_invulnerable = script.header[6] == 1;
  settings(std::clamp<int>(script.header[7], 0, 3), script.header[5] == 1);
  prepare_draw();
}
mission_runtime::~mission_runtime() = default;
void mission_runtime::settings(int level, bool infinite, bool lever) {
  difficulty = level;
  unlimited = infinite;
  combat_->settings(level, infinite, player_invulnerable);
  hercs_->settings(level);
  aircraft_->settings(lever);
}
auto mission_runtime::step(pilot_controls const &c, int16_t delta)->bool {
  if(finished) {
    return true;
  }
  // Complete the previous frame even when a headless caller does not rasterize it.
  prepare_draw();
  controls = c;
  timing.delta = delta;
  effects_->context(delta, camera_.translation, effects_detail, herc_detail);
  buildings_->effects_detail = effects_detail;
  finished = run_mission_tick(timing, *this);
  if(!timing.frozen) {
    clock = wrap_long(int64_t(clock) + timing.delta);
  }
  ++ticks;
  return finished;
}
auto mission_runtime::results()->mission_results {
  bool success = rules_->evaluate_objectives().status == 9;
  std::vector<result_actor> actors;
  std::vector<size_t> indices(scene.actors.size(), size_t(-1));
  // The native HERC pool prepends new allocations. Its reverse salvage walk
  // therefore visits creation order, unlike the pool order supplied here.
  for(auto const &u : std::views::reverse(combat_->ordered_units())) {
    if(auto h = combat_->herc(u.id)) {
      indices[u.id] = actors.size();
      result_actor a{
          &h->health.components, &h->table,     h->profile().field(82), u.side, h->health.destroyed,
          h->health.immobile,    h->no_salvage, h->score.kills,         {}};
      for(size_t i = 0; i < h->mounts.size(); ++i) {
        if(h->weapons[i].id && h->weapons[i].id != 27) {
          a.mounts.push_back({int16_t(h->weapons[i].id), h->mounts[i].slot});
      }
        }
      actors.push_back(std::move(a));
    }
  }
  std::vector<size_t> squad;
  for(auto id : scene.groups.at(scene.actors.at(player()).group).actors) {
    squad.push_back(indices.at(id));
  }
  return collect_mission_results(success, flags[20], actors, indices.at(player()), squad,
                                 combat_->recovered_weapons);
}
auto mission_runtime::developer_command(int key, bool enabled, size_t viewed, bool recording)->bool {
  std::vector<developer_subject> subjects;
  for(auto const &u : combat_->ordered_units()) {
    auto const &a = scene.actors[u.id];
    subjects.push_back({int(u.id), bool(combat_->herc(u.id)), u.side, u.waiting, u.destroyed,
                        a.position, {a.pitch, a.roll, a.heading}});
  }
  developer_.frozen = timing.frozen;
  developer_.step = timing.step;
  auto action = earthsiege2::developer_command(developer_, key, enabled, timing.playback, recording,
                                               subjects, int(player()), int(viewed));
  timing.frozen = developer_.frozen;
  timing.step = developer_.step;
  if(action.moved >= 0) {
    auto const &a = *std::ranges::find(subjects, action.moved, &developer_subject::id);
    motion_->place(size_t(a.id), a.position, a.angles[2]);
    combat_->refresh();
  }
  if(action.damaged >= 0) {
    combat_->developer_damage(size_t(action.damaged), action.component, action.amount, action.attacker);
  }
  return action.handled;
}
void mission_runtime::select_player_target(int target) {
  cockpit_selection = target;
}
void mission_runtime::choose_player_target(bool nearest) {
  std::vector<combatant> objects;
  for(auto const &u : combat_->ordered_units()) {
    if(!u.waiting) {
      objects.push_back(u);
  }
    }
  auto const &self = combat_->unit(player());
  if(nearest) {
    int target = nearest_player_target(objects, self);
    // The native nearest command leaves the existing selection when none qualify.
    if(target >= 0) {
      select_player_target(target);
    }
  } else {
    auto list = player_shortlist(objects, self);
    select_player_target(cycle_target(list, shortlist_head, cockpit_selection.value_or(self.target)));
    shortlist_head = list.empty() ? -1 : list.front();
  }
}
void mission_runtime::prepare_draw() {
  if(prepared_tick == ticks) {
    return;
  }
  prepared_tick = ticks;
  // Player_PerFrameCockpitUpdate runs after the systems pass, before drawing.
  auto const &self = combat_->unit(player());
  auto &h = *combat_->herc(player());
  int target = cockpit_selection.value_or(self.target);
  if(cockpit_visible && target >= 0 && !player_targetable(self, combat_->unit(target))) {
    target = -1;
  }
  h.update_selection(self.target >= 0 ? combat_distance(self, combat_->unit(self.target)) : 0,
                     missile_input.driving);
  for(auto &w : h.weapons) {
    push_energy_gauge(w);
    push_ammo_gauge(w, timing.delta);
  }
  // Cockpit commands change the view selection first. The original publishes
  // it to the HERC here, after weapon-selection and gauge exchange.
  bool target_changed = target != self.target;
  if(target_changed) {
    h.power.lamp = false;
    combat_->select_target(player(), target);
    synchronize_component_target();
  }
  pilot_->update_tracking(target_changed, target >= 0, timing.delta);
  // The cockpit retains its selection independently of the HERC. Destruction
  // can clear the latter during simulation; the following display pass
  // publishes the retained target again, including during the death view.
  cockpit_selection = target;
  effects_->flush();
  ordnance_->flush();
  pods_->flush();
}
auto mission_runtime::player() const->size_t {
  return *combat_->player();
}
auto mission_runtime::input()->int16_t {
  if(!controls.fire) {
    ordnance_->trigger_latched = false;
  }
  if(ordnance_->trigger_latched) {
    controls.fire = false;
  }
  missile_input.held = controls.fire;
  missile_input.axes = {controls.turn, controls.throttle};
  if(!timing.frozen) {
    missile_input.driving = false;
    combat_->herc(player())->trigger.eo[0] = 0;
  }
  return timing.delta;
}
auto mission_runtime::oldest(actor_pool pool)->std::optional<size_t> {
  if(pool == actor_pool::projectiles) {
    return ordnance_->oldest();
  }
  if(pool == actor_pool::meteors) {
    return pods_->oldest();
  }
  if(pool != actor_pool::structures && pool != actor_pool::hercs) {
    return effects_->oldest(pool);
  }
  auto const &p = pools[pool == actor_pool::hercs];
  return p.empty() ? std::nullopt : std::optional<size_t>{p.front()};
}
auto mission_runtime::newer(actor_pool pool, size_t id)->std::optional<size_t> {
  if(pool == actor_pool::projectiles) {
    return ordnance_->newer(id);
  }
  if(pool == actor_pool::meteors) {
    return pods_->newer(id);
  }
  if(pool != actor_pool::structures && pool != actor_pool::hercs) {
    return effects_->newer(pool, id);
  }
  auto const &p = pools[pool == actor_pool::hercs];
  auto at = std::ranges::find(p, id);
  return at == p.end() || ++at == p.end() ? std::nullopt : std::optional<size_t>{*at};
}
auto mission_runtime::effect(actor_pool pool, size_t id)->bool {
  if(pool == actor_pool::projectiles) {
    return ordnance_->tick(id, timing.delta, difficulty, missile_input, camera_.translation);
  }
  if(pool == actor_pool::meteors) {
    return pods_->tick(id, timing.delta, camera_.translation);
  }
  return effects_->tick(pool, id);
}
void mission_runtime::defer_remove(actor_pool pool, size_t id) {
  effects_->defer_remove(pool, id);
  if(pool == actor_pool::projectiles) {
    ordnance_->defer_remove(id);
  }
  if(pool == actor_pool::meteors) {
    pods_->defer_remove(id);
  }
}
auto mission_runtime::groups() const->size_t {
  return scene.groups.size();
}
auto mission_runtime::waiting(size_t g) const->bool {
  return scene.groups.at(g).deployment >= 0;
}
auto mission_runtime::group_of(actor_pool, size_t id) const->size_t {
  return scene.actors.at(id).group;
}
void mission_runtime::structure(size_t id) {
  buildings_->tick(id, timing.delta);
}
void mission_runtime::deploy(size_t g) {
  rules_->tick_deployment(g);
}
void mission_runtime::orders(size_t g) {
  rules_->tick_orders(g);
  for(auto id : scene.groups[g].actors) {
    if(scene.actors[id].kind == actor_kind::herc) {
      hercs_->tick(id, timing.delta);
    } else if(scene.actors[id].kind == actor_kind::flyer) {
      aircraft_->tick(id, timing.delta);
    }
  }
}
auto mission_runtime::player_input(mission_tick_state &state)->bool {
  controls.fire = missile_input.held;
  controls.turn = missile_input.axes[0];
  controls.throttle = missile_input.axes[1];
  // The command can end the mission, but the original finishes this input
  // update before returning that result to Sim_MainTick.
  bool ended = primary_command && primary_command(controls);
  auto id = player();
  auto h = combat_->herc(id);
  // The automatic death view takes the device axes on the following tick.
  // Player input is still called: its zero axes retain the current throttle,
  // after the inert behaviour has applied its own braking step.
  if(death_countdown >= 0) {
    controls.turn = controls.throttle = controls.twist = controls.pitch = 0;
    controls.fire = false;
    controls.camera = true;
  }
  trigger_result fire;
  if(aircraft_->flies(id)) {
    if(!state.frozen) {
      aircraft_->control(id, {controls.turn, controls.throttle, controls.twist, controls.pitch}, state.delta);
    }
    if(!controls.camera) {
      fire = h->shoot(controls.fire, unlimited, int(id), combat_->world(id));
    }
  } else {
    auto const &self = combat_->unit(id);
    int target = self.target;
    bool live = target >= 0 && !combat_->unit(target).destroyed;
    pilot_->target(live ? std::optional{combat_->target_point(target)} : std::nullopt,
                   target >= 0 ? combat_distance(self, combat_->unit(target)) : 0);
    fire = pilot_->input(controls, state.delta, unlimited);
    combat_->unit(id).twist = pilot_->turret().twist;
  }
  ordnance_->fire(fire.shots);
  if(!controls.camera) {
    auto const &actor = scene.actors[id];
    int target = h->health.target;
    motion_->firing_line(player_firing_line(
        actor.position, actor.heading, combat_->unit(id).twist,
        target >= 0 ? std::optional{scene.actors.at(target).position} : std::nullopt, fire.fired));
  }
  missile_input.driving = missile_input.driving || h->trigger.eo[0];
  if(player_commands) {
    player_commands();
  }
  return ended;
}
void mission_runtime::action_timers() {
  rules_->tick_timers(timing.delta);
}
void mission_runtime::actions() {
  rules_->tick_actions();
}
void mission_runtime::synchronize_component_target() {
  int target = combat_->unit(player()).target;
  if(target != component_target) {
    component_target = target;
    selected_component.reset();
    // Clearing selection does not reset the pod's own cursor or decay timer.
    if(target >= 0) {
      component_lock.reset(combat_->herc(target) != nullptr);
    }
  }
}
void mission_runtime::cycle_target_component() {
  synchronize_component_target();
  auto const &weapons = combat_->herc(player())->weapons;
  if(component_target < 0 ||
     !std::ranges::any_of(weapons, [](auto const &w){ return w.id == 29 && !w.destroyed; })) {
    return;
  }
  if(auto h = combat_->herc(component_target)) {
    component_lock.cycle(h->health.components.active);
  } else if(auto s = combat_->structure(component_target)) {
    component_lock.cycle(s->active, false);
  } else {
    component_lock.cycle({}, false);
  }
}
auto mission_runtime::target_component() const->std::optional<int> {
  return component_target == combat_->unit(player()).target ? selected_component : std::nullopt;
}
auto mission_runtime::target_point() const->vec3<int32_t> {
  int target = combat_->unit(player()).target;
  if(target < 0) {
    return combat_->unit(player()).position;
  }
  return target == component_target ? target_aim : combat_->target_point(target);
}
void mission_runtime::view() {
  synchronize_component_target();
  selected_component.reset();
  auto const &self = combat_->unit(player());
  if(self.target >= 0) {
    auto const &weapons = combat_->herc(player())->weapons;
    auto pod = std::ranges::find_if(weapons, [](auto const &w){ return w.id == 29 && !w.destroyed; });
    target_aim = combat_->target_point(self.target);
    if(pod != weapons.end() && combat_distance(self, combat_->unit(self.target)) < 30000) {
      if(auto h = combat_->herc(self.target)) {
        selected_component =
            component_lock.resolve(h->health.components.active, pod->cached_damage, timing.delta);
      } else if(auto s = combat_->structure(self.target)) {
        selected_component = component_lock.resolve(s->active, pod->cached_damage, timing.delta, false);
      }
      if(selected_component) {
        target_aim = combat_->component_point(self.target, size_t(*selected_component));
      }
    }
  }
  camera_ = pilot_->eye();
  aircraft_->camera(camera_.translation);
  motion_->camera(camera_.translation);
}
void mission_runtime::detection() {
  combat_->tick_detection(timing.delta);
}
void mission_runtime::systems(size_t id) {
  combat_->tick_systems(id, timing.delta, clock, [&](auto shots){ ordnance_->fire(shots); });
  hercs_->systems(id, timing.delta);
}
auto mission_runtime::dead(size_t id) const->bool {
  return combat_->unit(id).destroyed;
}
auto mission_runtime::status()->int {
  return rules_->poll(timing.delta);
}
void mission_runtime::outnumbered_damage() {
  auto group = scene.actors[player()].group;
  for(auto id : scene.groups[group].actors) {
    if(!combat_->herc(id) || rules_->clear_of_threats(id)) {
      continue;
    }
    int friendly{}, hostile{};
    auto const &self = combat_->unit(id);
    for(auto const &other : combat_->ordered_units()) {
      if(other.waiting || rules_->out_of_action(other.id)) {
        continue;
      }
      int range{}, strength{};
      if(auto h = combat_->herc(other.id)) {
        range = 45000;
        strength = h->profile().field(82);
      } else if(other.kind == combat_kind::aircraft) {
        range = 50000;
        strength = 500;
      } else if(scene.actors[other.id].kind == actor_kind::structure &&
                structures.at(scene.actors[other.id].type).armament) {
        range = 35000;
        strength = 500;
      }
      vec3<int32_t> d;
      for(size_t i = 0; i < 3; ++i) {
        d[i] = wrap_long(int64_t(self.position[i]) - other.position[i]);
      }
      if(!range || fast_distance(d) >= range) {
        continue;
      }
      (other.side == self.side ? friendly : hostile) += strength;
    }
    friendly = std::max(friendly - 600, 0);
    for(; friendly < hostile; hostile -= 400) {
      combat_->spread_damage(id, 64, 64);
    }
  }
}
auto mission_runtime::death_camera()->bool {
  if(death_countdown < 0) {
    death_countdown = aircraft_->flies(player()) ? 6000 : 20000;
  }
  death_countdown = countdown_long(death_countdown, timing.delta);
  return !death_countdown;
}
auto mission_runtime::alert(int status)->int {
  final_status = status;
  return show_alert ? show_alert(status) : -1;
}
auto mission_runtime::effect_available() const->bool {
  return !effects_ || effects_->available();
}
void mission_runtime::emit(combat_event const &e) {
  if(e.kind == combat_event_kind::shadow_removed && motion_) {
    auto &shadows = motion_->feet(e.actor).shadows;
    if(size_t(e.other) < shadows.size()) {
      shadows[e.other].present = false;
    }
  }
  if(effects_) {
    effects_->handle(e);
  }
  if(e.kind == combat_event_kind::squadmate_downed) {
    flags[10] = wrap_word(int(flags[10]) + 1);
  }
  if(rules_) {
    rules_->handle(e);
  }
  if(hercs_) {
    hercs_->handle(e);
  }
  if(aircraft_ && e.kind == combat_event_kind::aircraft_destroyed) {
    aircraft_->killed(size_t(e.actor));
  }
  notices.push_back(e);
}
void mission_runtime::mission_message(int id, bool command) {
  emit({combat_event_kind::message, -1, int(command), id});
}
void mission_runtime::order_changed(size_t g) {
  if(hercs_) {
    hercs_->orders_changed(g);
  }
  if(aircraft_) {
    aircraft_->orders_changed(g);
  }
}
void mission_runtime::launch_drop_pod(size_t g, vec3<int32_t> const &p) {
  if(pods_) {
    pods_->launch(g, p);
  }
}
auto mission_runtime::take_events()->std::vector<combat_event> {
  return std::exchange(notices, {});
}
} // namespace earthsiege2

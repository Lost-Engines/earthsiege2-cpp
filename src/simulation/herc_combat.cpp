#include "herc_combat.h"
#include <algorithm>
#include "simulation/fire_chain.h"
#include "simulation/fixed_math.h"
#include "simulation/footsteps.h"
namespace earthsiege2 {
combat_catalog::combat_catalog(resource_store const &resources)
    : weapons{read_weapon_templates(resources.read("dat/weapons.dat"))},
      projectiles{read_projectile_types(resources.read("dat/proj.dat"))},
      weapon_models{read_model(resources.read("dts/mechwpns.dts"))} {}
namespace {
auto stem(scene_actor const &actor)->std::string {
  return actor.model.substr(4, actor.model.size() - 8);
}
auto mount_offset(hardpoint const &m, weapon_template const &t)->vec3<int16_t> {
  auto offset = m.offset;
  if(m.mounting < 2) {
    offset[2] = wrap_word(offset[2] + (m.mounting ? -1 : 1) * t.side[2]);
  } else if(m.mounting < 4) {
    offset[0] = wrap_word(offset[0] + (m.mounting == 2 ? -1 : 1) * t.side[0]);
  }
  return offset;
}
} // anonymous namespace
herc_combat::herc_combat(resource_store const &resources, combat_catalog const &c, scene_actor const &actor,
                         model_rig const &r)
    : catalog{c},
      rig{r},
      mounts{read_hardpoints(resources.read("gl/" + stem(actor) + ".gl"))},
      table{read_damage_table(resources.read("dmg/" + stem(actor) + ".dmg"))},
      health{table} {
  if(!rig.profile || !rig.root || !rig.pose) {
    throw std::runtime_error{"HERC combat requires a complete model rig"};
  }
  auto spheres = read_collision_model(resources.read("col/" + stem(actor) + ".col"));
  for(auto const &m : mounts) {
    auto fit = std::ranges::find(actor.weapons, m.slot, &loadout_slot::slot);
    int16_t id = fit == actor.weapons.end() ? 0 : std::max<int16_t>(fit->weapon, 0);
    weapons.push_back(make_weapon(id, fit == actor.weapons.end() ? 0 : fit->ammo, c.weapons, c.projectiles));
    auto &w{weapons.back()};
    firing_state state;
    state.mounting = m.mounting;
    state.offset = m.offset;
    state.selectable = id && id != 27 && !equipment_pod(id);
    state.cells = 0;
    w.model_present = false;
    if(id && id != 27) {
      auto const &t{c.weapons.at(id)};
      fit_weapon_damage(table, m.slot, t);
      if(m.mounting < 4 && t.models[m.mounting] >= 0) {
        auto const &shape{std::get<shape_part>(c.weapon_models.roots.at(t.models[m.mounting]).content)};
        w.model_present = true;
        if(!shape.cell_frame_counts.empty()) {
          state.cells = shape.cell_frame_counts[0];
        }
      }
      auto offset = mount_offset(m, t);
      bool replaced{false};
      for(auto &node : spheres) {
        for(auto &cluster : node.clusters) {
          if(cluster.component == 19 + m.slot) {
            cluster.spheres = t.collision.spheres;
            for(auto &sphere : cluster.spheres) {
              for(size_t axis{0}; axis < 3; ++axis) {
                sphere[axis] = wrap_word(int(sphere[axis]) + offset[axis]);
              }
            }
            replaced = true;
            break;
          }
        }
        if(replaced) {
          break;
        }
      }
    }
    if(state.selectable && power.selected < 0) {
      power.selected = weapons.size() - 1;
    }
    firing.push_back(state);
  }
  link_flags.resize(weapons.size());
  for(auto &g : fire_groups) {
    g.resize(weapons.size());
  }
  for(size_t i{0}; i < weapons.size(); ++i) {
    fire_groups[0][i] = firing[i].selectable;
  }
  health = herc_health_state{table};
  health.position = actor.position;
  size_t shadows{0};
  while(shadows < 5 && rig.profile->raw[112 + shadows] < 128) {
    ++shadows;
  }
  health.shadows.resize(shadows, true);
  health.shadow_count = shadows;
  no_salvage = !profile().field(82);
  health.shields.balance = 512;
  health.shields.original = profile().field(190);
  update_shield_capacity(health, table, profile(), context());
  health.shields.front = wrap_word(int(health.shields.capacity) * health.shields.balance >> 10);
  health.shields.rear = wrap_word(health.shields.capacity - health.shields.front);
  power.pool = 10000;
  power.reactor = std::ranges::any_of(weapons, [](auto const &w){return w.id == 32;}) ? 40 : 20;
  power.shield = health.shields;
  trigger.single = false;
  anchors.resize(table.pieces.size());
  for(auto const &node : spheres) {
    for(auto const &cluster : node.clusters) {
      auto bound = cluster_bound(cluster.spheres);
      anchors.at(cluster.component) = {node.part, {bound[0], bound[1], bound[2]}};
    }
  }
  collision = std::make_unique<collision_geometry>(std::move(spheres));
}
auto herc_combat::context() const->herc_damage_context {
  herc_damage_context result;
  for(size_t i{0}; i < mounts.size(); ++i) {
    auto id = weapons[i].id;
    result.mounts.push_back(id && id != 27 ? mounts[i].slot : -1);
    if(id == 30) {
      result.shield_pod = i;
    }
  }
  return result;
}
auto herc_combat::component_frame(size_t index, model_transform const &world) const->model_transform {
  if(index >= anchors.size()) {
    return world;
  }
  auto const &a{anchors.at(index)};
  auto frame = world;
  if(a.part > 0) {
    auto node = model_part_node(*rig.root, a.part);
    if(node >= 0) {
      frame = compose_transforms(rig.pose->transforms().at(node), world);
    }
  }
  frame.translation = transform_point(vector_cast<int32_t>(a.centre), frame);
  return frame;
}
auto herc_combat::component_position(size_t index, model_transform const &world) const->vec3<int32_t> {
  if(index >= anchors.size()) {
    return world.translation;
  }
  auto const &a{anchors[index]};
  auto point = vector_cast<int32_t>(a.centre);
  if(a.part > 0) {
    auto node = model_part_node(*rig.root, a.part);
    if(node >= 0) {
      point = transform_point(point, rig.pose->transforms().at(node));
    }
  }
  // Mech_GetComponentPosition rounds in bone space, then again in world space.
  // Composing first can move the aim point by a unit and change an AI shot.
  return transform_point(point, world);
}
auto herc_combat::hit(projectile_ray const &ray, model_transform const &world) const
->std::optional<component_hit> {
  auto in_ray = compose_transforms(world, inverse_transform(ray.frame));
  return collision->hit(*rig.root, rig.pose->transforms(), in_ray, ray.length, ray.slack,
                        health.components.active);
}
void herc_combat::squad_condition(std::span<int16_t const, 33> values) {
  auto share{[](int16_t condition, int16_t maximum){
    return wrap_word((100 - int(condition)) * maximum / 100);
  }};
  auto &h{health.components};
  for(size_t i{0}; i < 19; ++i) {
    h.main.at(i) = i < 13 ? share(values[i], table.pieces.at(i).armour) : 0;
  }
  for(size_t i{0}; i < 12; ++i) {
    h.internals.at(i) = i < 9 ? share(values[13 + i], table.internals.at(i)) : 0;
  }
  for(size_t i{0}; i < 10; ++i) {
    auto armour = table.pieces.at(19 + i).armour;
    auto maximum = table.internals.at(12 + i);
    auto amount = share(values[23 + i], wrap_word(armour + maximum));
    if(amount > armour) {
      h.main[19 + i] = -1;
      h.internals[12 + i] = maximum < wrap_word(amount - armour) ? -1 : wrap_word(amount - armour);
    } else {
      h.main[19 + i] = amount;
    }
  }
}
void herc_combat::damage(size_t component, int16_t amount, int attacker, herc_damage_context c,
                         random_state &random, herc_damage_effects &effects) {
  struct adapter : herc_damage_effects {
    herc_combat &a;
    random_state &random;
    herc_damage_effects &out;
    adapter(herc_combat &a, random_state &random, herc_damage_effects &out)
        : a{a},
          random{random},
          out{out} {}
    void destroyed(size_t i, bool &major) override {
      out.destroyed(i, major);
    }
    void message(int id) override {
      out.message(id);
    }
    void weapon(size_t i, int16_t before, int16_t after) override {
      auto &w{a.weapons.at(i)};
      weapon_condition(w, w.projectile < 0 ? nullptr : &a.catalog.projectiles.at(w.projectile), before, after,
                       random, [&]{out.lost_mount(i);});
      out.weapon(i, before, after);
    }
    void remove_shadow(size_t i) override {
      out.remove_shadow(i);
    }
    void credit(int who, bool stopped, bool dead) override {
      out.credit(who, stopped, dead);
    }
    void report(bool dead) override {
      out.report(dead);
    }
    void action() override {
      out.action();
    }
    void install(herc_state state) override {
      out.install(state);
    }
    void release_target(int who) override {
      out.release_target(who);
    }
    void pump() override {
      out.pump();
    }
  } adapter{*this, random, effects};
  auto own = context();
  c.mounts = std::move(own.mounts);
  c.shield_pod = own.shield_pod;
  damage_herc(health, table, profile(), c, component, amount, attacker, random, adapter);
}
void herc_combat::spread_damage(int16_t maximum, int16_t odds, herc_damage_context c, random_state &random,
                                herc_damage_effects &effects) {
  if(!maximum) {
    return;
  }
  for(size_t i{0}; i < 29; ++i) {
    if(health.components.active.at(i) && (random.next() & 255) < odds) {
      auto roll = random.bounded(maximum) + (maximum >> 1);
      damage(i, wrap_word(fixed_multiply(roll, health.components.maximum(table, i), 8)), -1, c, random,
             effects);
    }
  }
}
void herc_combat::starting_condition(int16_t percent, herc_damage_context c, random_state &random,
                                     herc_damage_effects &effects) {
  int16_t spread{0};
  if(percent >= 0 && percent < 80) {
    if(percent >= 60) {
      spread = 50;
    } else if(percent >= 40) {
      spread = 80;
    } else if(percent >= 20) {
      spread = 120;
      health.components.internals.at(5) = table.internals.at(5);
      no_salvage = true;
    } else {
      spread = 150;
      damage((random.next() & 1) ? 7 : 8, 32000, -1, c, random, effects);
      if(profile().field(72) > 2) {
        damage((random.next() & 1) ? 13 : 14, 32000, -1, c, random, effects);
      }
      health.immobile = true;
      collapsed = true;
      no_salvage = true;
    }
  }
  spread_damage(spread, wrap_word(spread + 25), c, random, effects);
}
auto herc_combat::bones() const->std::vector<model_transform> {
  std::vector<model_transform> result;
  for(auto const &m : mounts) {
    auto node = model_part_node(*rig.root, m.part);
    result.push_back(node >= 0 ? rig.pose->transforms().at(node) : model_transform{});
  }
  return result;
}
auto herc_combat::linked() const->std::optional<size_t> {
  if(power.selected < 0 || !link_flags.at(power.selected)) {
    return {};
  }
  int target = power.selected + mounts.at(power.selected).link;
  if(target < 0 || size_t(target) >= weapons.size() || target == power.selected) {
    return {};
  }
  auto const &a{weapons[power.selected]};
  auto const &b{weapons[target]};
  if(!b.id || b.id == 27 || a.id != b.id) {
    return {};
  }
  return size_t(target);
}
auto herc_combat::toggle_link()->bool {
  if(power.selected < 0) {
    return false;
  }
  int selected = power.selected;
  int target = selected + mounts.at(selected).link;
  if(target < 0 || size_t(target) >= weapons.size() || target == selected || !weapons[selected].id ||
     weapons[selected].id != weapons[target].id) {
    return false;
  }
  link_flags[selected] = !link_flags[selected];
  link_flags[target] = !link_flags[target];
  return true;
}
auto herc_combat::in_group(size_t index) const->bool {
  return fire_groups.at(fire_group).at(index);
}
void herc_combat::set_selection(int at) {
  if(at == power.selected) {
    return;
  }
  if(at >= 0 && link_flags.at(at) && mounts.at(at).link < 0) {
    at += mounts[at].link;
  }
  power.selected = at;
  trigger.eo[0] = 0;
}
auto herc_combat::select_row(int row, bool chain)->bool {
  for(size_t i{0}; i < mounts.size(); ++i) {
    auto &w{weapons[i]};
    if(mounts[i].chain != row || !w.id || w.id == 27) {
      continue;
    }
    if(equipment_pod(w.id)) {
      if(w.destroyed) {
        return false;
      }
      if(w.id == 18) {
        ecm_enabled = !ecm_enabled;
        return true;
      }
      if(w.id == 31) {
        turbo_enabled = !turbo_enabled;
        return true;
      }
      return false;
    }
    if(chain) {
      return toggle_chain(row);
    } else {
      if(!firing[i].selectable) {
        return false;
      }
      set_selection(int(i));
      trigger.single = true;
    }
    return true;
  }
  return false;
}
auto herc_combat::toggle_chain(int row)->bool {
  for(size_t i{0}; i < mounts.size(); ++i) {
    auto &w{weapons[i]};
    if(mounts[i].chain != row || !w.id || catalog.weapons.at(w.id).range <= 0) {
      continue;
    }
    fire_groups[fire_group][i] = !fire_groups[fire_group][i];
    if(!ammunition_weapon(w.id) && !w.target && !w.destroyed) {
      w.target = 820;
    }
    return true;
  }
  return false;
}
void herc_combat::set_group(int group) {
  if(group < 0 || group > 2 || group == fire_group) {
    return;
  }
  fire_group = group;
  if(power.selected >= 0 && !in_group(power.selected)) {
    bool single = trigger.single;
    select_next();
    trigger.single = single;
  }
}
void herc_combat::select_next(int direction) {
  std::vector<chain_mount> entries;
  for(size_t i{0}; i < mounts.size(); ++i) {
    entries.push_back({firing[i].selectable, link_flags[i], in_group(i), mounts[i].link});
  }
  set_selection(step_fire_chain(entries, power.selected, direction));
  trigger.single = false;
}
auto herc_combat::can_fire(size_t i, int range, bool follow_link) const->bool {
  auto const &w{weapons.at(i)};
  auto const &t{catalog.weapons.at(w.id)};
  if(!weapon_ready(w, t) || (range && !weapon_in_range(t, range))) {
    return false;
  }
  auto kind = ammunition_kind(w, catalog.projectiles);
  if(kind != 5 && kind != 3 && (kind < 0 || kind >= 5 || !power.locks[kind])) {
    return false;
  }
  if(!follow_link && link_flags[i]) {
    int partner = int(i) + mounts[i].link;
    if(partner >= 0 && size_t(partner) < weapons.size() && partner != int(i)) {
      return can_fire(partner, range, true);
    }
  }
  return true;
}
void herc_combat::update_selection(int range, bool missile_flown) {
  for(auto &w : weapons) {
    if(w.id == 31) {
      if(!turbo_enabled) {
        w.turbo_engaged = false;
      } else if(!w.turbo_engaged && w.charge > 600) {
        w.turbo_engaged = true;
      } else if(w.turbo_engaged && w.charge < 1) {
        w.turbo_engaged = false;
        w.charge = 0;
      }
      turbo_enabled = w.turbo_engaged;
    }
  }
  for(size_t i{0}; i < weapons.size(); ++i) {
    if(!link_flags[i] || (!weapons[i].destroyed && firing[i].selectable)) {
      continue;
    }
    int partner = int(i) + mounts[i].link;
    if(partner >= 0 && size_t(partner) < weapons.size() && partner != int(i)) {
      link_flags[i] = link_flags[partner] = false;
      set_selection(partner);
    }
  }
  if(power.selected < 0 || trigger.single || missile_flown || can_fire(power.selected, range)) {
    return;
  }
  int original = power.selected;
  for(size_t step{0}; step <= weapons.size(); ++step) {
    select_next();
    if(can_fire(power.selected, range)) {
      return;
    }
    if(power.selected == original) {
      break;
    }
  }
  power.selected = original;
}
auto herc_combat::combat_rating() const->int16_t {
  auto const &c{health.components};
  int32_t rating = profile().field(66);
  auto percent{[](int current, int maximum){
    return current < 0 ? 256 : maximum ? (current << 8) / maximum : 0;
  }};
  for(size_t i{0}; i < weapons.size(); ++i) {
    auto const &w{weapons[i]};
    auto const &t{catalog.weapons.at(w.id)};
    if(!w.id || w.id == 27 || (ammunition_weapon(w.id) && w.rounds < (t.magazine >> 3))) {
      continue;
    }
    int main = c.main.at(19 + i);
    int sub = c.internals.at(12 + i);
    int armour = table.pieces.at(19 + i).armour;
    int internal = table.internals.at(12 + i);
    auto damage = percent((main < 0 ? armour : main) + (sub < 0 ? internal : sub), armour + internal);
    if(damage >= 0) {
      rating = wrap_long(int64_t(rating) + ((t.combat_value * (256 - damage)) >> 8));
    }
  }
  for(size_t i{0}; i < 19; ++i) {
    auto damage = percent(c.main.at(i), table.pieces.at(i).armour);
    if(damage >= 0) {
      rating = wrap_long(int64_t(rating) + ((table.pieces.at(i).armour * (256 - damage)) >> 8));
    }
  }
  for(size_t i{0}; i < 10; ++i) {
    if(table.internals.at(i) && c.internal_percent(table, i) > 180) {
      rating = wrap_long(int64_t(rating) - profile().field(124 + 2 * i));
    }
  }
  return wrap_word(rating >> 4);
}
auto herc_combat::fire(size_t slot, int owner, model_transform const &world)->std::vector<shot_request> {
  auto transforms = bones();
  return fire_weapon(weapons.at(slot), firing.at(slot), catalog.weapons.at(weapons.at(slot).id),
                     catalog.projectiles, {world, transforms.at(slot), owner, false, travel_speed});
}
void herc_combat::converge(int32_t range) {
  for(size_t i{0}; i < mounts.size(); ++i) {
    auto offset = mount_offset(mounts[i], catalog.weapons.at(weapons[i].id));
    auto aim = range ? aim_angles({offset[0], offset[1], offset[2] - profile().field(100)}, {0, range, 0})
                     : vec3<int16_t>{};
    firing[i].aim = {mounts[i].pitch_node >= 0 ? int16_t(0) : aim[0],
                     mounts[i].yaw_node >= 0 ? int16_t(0) : aim[2]};
  }
}
auto herc_combat::shoot(bool pressed, bool unlimited, int owner, model_transform const &world)
->trigger_result {
  if(power.selected < 0 || health.destroyed) {
    return {};
  }
  auto transforms = bones();
  return trigger_weapon(weapons, firing, catalog.weapons, catalog.projectiles, transforms, world,
                        power.selected, linked(), trigger, pressed, unlimited, owner, travel_speed);
}
auto herc_combat::systems(systems_context const &c, combatant const &self, combatant const *target,
                          model_transform const &world, int16_t delta, int32_t clock, random_state &random,
                          systems_world &effects,
                          std::function<void(std::span<shot_request const>)> const &deliver)
->std::vector<shot_request> {
  struct hooks : weapon_tick_hooks {
    herc_combat &a;
    model_transform const &world;
    combatant const &self;
    bool unlimited;
    std::vector<model_transform> bones;
    std::vector<shot_request> shots;
    std::function<void(std::span<shot_request const>)> const &deliver;
    hooks(herc_combat &a, model_transform const &world, combatant const &self, bool unlimited,
          std::function<void(std::span<shot_request const>)> const &deliver)
        : a{a},
          world{world},
          self{self},
          unlimited{unlimited},
          bones{a.bones()},
          deliver{deliver} {}
    void begin(size_t i, weapon_state &w, int16_t delta) override {
      begin_firing_tick(w, a.firing[i], delta);
    }
    void end(size_t i, weapon_state &w) override {
      auto next = end_firing_tick(w, a.firing[i], a.catalog.weapons.at(w.id), a.catalog.projectiles,
                                  {world, bones[i], self.id, unlimited, a.travel_speed});
      // Deferred weapon releases execute inside energy arbitration, before
      // shield charging and lock/LOS updates. Damage and RNG are immediate.
      if(deliver) {
        deliver(next);
      } else {
        shots.insert(shots.end(), next.begin(), next.end());
      }
    }
  } hooks{*this, world, self, c.unlimited, deliver};
  power.shield = health.shields;
  tick_power_and_locks(weapons, catalog.projectiles, power, c, self, target, delta, clock, random, effects,
                       &hooks);
  health.shields = power.shield;
  if(c.player && health.shields.front + health.shields.rear > 1500) {
    impact.shields_down = false;
  }
  return std::move(hooks.shots);
}
} // namespace earthsiege2

#include "mission_structures.h"
#include <algorithm>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
struct mission_structures::callbacks : structure_weapon_world {
  mission_structures &m;
  size_t id;
  callbacks(mission_structures &m, size_t id)
    : m{m},
      id{id} {}
  auto acquire(int16_t mask, int16_t cone, int16_t heading)->int override {
    std::vector<combatant> objects;
    for(auto const &u : m.combat.ordered_units()) {
      if(!u.waiting) {
        objects.push_back(u);
      }
    }
    auto self = m.combat.unit(id);
    self.heading = heading;
    int selected = m.combat.player() ? m.combat.unit(*m.combat.player()).target : -1;
    return acquire_target(objects, self, mask, cone, m.scene.random, 0, selected).winner;
  }
  auto target(int who)->structure_target override {
    auto const &a{m.scene.actors.at(who)};
    structure_target result{a.position, {}, 0, a.heading};
    if(a.kind == actor_kind::herc) {
      auto h = m.combat.herc(who);
      // Mech_GetViewMounts reads the second triple from DAT offsets 102/104.
      // Its in-memory type record has a two-byte prefix absent from the file.
      result.aim = {0, h->profile().field(102), h->profile().field(104)};
      result.speed = m.target_speed ? m.target_speed(size_t(who)) : h->travel_speed;
    } else if(a.kind == actor_kind::structure) {
      result.aim[2] = m.types.at(a.type).aim_height;
    }
    if(a.kind == actor_kind::flyer && m.target_speed) {
      result.speed = m.target_speed(size_t(who));
    }
    return result;
  }
  void select(int target) override {
    m.combat.select_target(id, target);
  }
  void seek(int sequence, uint16_t fraction) override {
    m.combat.seek_building(id, sequence, fraction);
  }
  void pose() override {
    m.combat.pose_building(id);
  }
  auto turret_frame()->model_transform override {
    auto const &rig{m.combat.model(id)};
    auto node = model_part_node(*rig.root, 2);
    return node >= 0 ? rig.pose->transforms().at(node) : model_transform{};
  }
  void fire(shot_request const &request, int target) override {
    auto shot = request;
    shot.owner = int(id);
    if(shot.kind == shot_kind::beam) {
      shot.projectile = m.combat.catalog.weapons.at(8).projectile;
    }
    // LC_BASE owns the station target only across Rocket_Fire. Its station
    // pointers neither hold target references nor contribute to attacker counts.
    int previous = m.combat.unit(id).target;
    if(shot.kind == shot_kind::rocket) {
      m.combat.select_target(id, target);
    }
    m.ordnance.fire(std::span{&shot, 1});
    if(shot.kind == shot_kind::rocket) {
      m.combat.select_target(id, previous);
    }
  }
};
mission_structures::mission_structures(resource_store const &r, mission_scene &s, mission_combat &c,
                                       mission_motion &m, mission_rules &ru, mission_ordnance &o)
    : scene{s},
      combat{c},
      motion{m},
      rules{ru},
      ordnance{o},
      types{read_structure_types(r.read("dat/bases.dat"))},
      weapons{read_transport_weapons(r.read("dat/lc_wpns.dat"))},
      towers(s.actors.size()),
      transports(s.actors.size()),
      vehicles(s.actors.size()) {
  if(weapons.size() != 3) {
    throw std::runtime_error{"transport requires three weapon slots"};
  }
  for(size_t id{0}; id < s.actors.size(); ++id) {
    if(s.actors[id].kind == actor_kind::structure) {
      towers[id].flash_timer = types.at(s.actors[id].type).cell_interval;
    }
  }
}
void mission_structures::tick(size_t id, int16_t delta) {
  auto const &a{scene.actors.at(id)};
  if(a.kind != actor_kind::structure || a.waiting) {
    return;
  }
  bool vehicle = ground_vehicle_type(a.type);
  bool mobile_group = vehicle && !scene.groups.at(a.group).actors.empty() &&
                      combat.unit(scene.groups[a.group].actors.front()).kind == combat_kind::other;
  bool tower_type = a.type == 8 || a.type == 11 || a.type == 32 || a.type == 35;
  auto const &type{types.at(a.type)};
  bool armed = tower_type || (mobile_group && type.armament);
  bool transport_type = a.type == 34;
  bool dead = combat.unit(id).destroyed;
  combat.tick_building(id, delta, effects_detail, dead || (!armed && !transport_type));
  if(dead) {
    return;
  }
  callbacks cb{*this, id};
  if(armed) {
    auto &s{towers[id]};
    auto const &rig{combat.model(id)};
    auto cells = rig.pose->cell_frames();
    auto const &counts{std::get<shape_part>(rig.root->content).cell_frame_counts};
    s.target = combat.unit(id).target;
    s.cell = type.cell_sequence >= 0 ? cells.at(type.cell_sequence) : 0;
    tower_context c{combat.world(id),
                    a.heading,
                    type.armament,
                    combat.catalog.projectiles.at(2).speed,
                    int16_t(type.cell_sequence >= 0 ? counts.at(type.cell_sequence) : 1),
                    type.cell_interval,
                    delta};
    tick_tower(s, c, scene.random, cb);
    if(type.cell_sequence >= 0) {
      cells.at(type.cell_sequence) = s.cell;
    }
    if(mobile_group && s.target < 0) {
      seek_tower(s, {wrap_word(-s.angles[0]), 0, s.angles[1]}, cb);
    }
    combat.unit(id).twist = s.angles[1];
  } else if(transport_type) {
    auto const &health{*combat.structure(id)};
    std::vector<int16_t> damage;
    std::vector<int16_t> maxima;
    for(size_t i{0}; i < health.parts.size(); ++i) {
      damage.push_back(health.parts[i].damage);
      maxima.push_back(type.components[i].maximum_damage);
    }
    auto const &beam{combat.catalog.weapons.at(8)};
    transport_context c{a.position,
                        {a.pitch, a.roll, a.heading},
                        damage,
                        maxima,
                        std::span<transport_weapon const, 3>{weapons.data(), 3},
                        beam.range,
                        beam.shot_cost,
                        delta};
    tick_transport(transports[id], c, scene.random, cb);
    combat.unit(id).unarmed = transports[id].disarmed;
  }
  if(mobile_group && !combat.unit(id).destroyed) {
    move(id, delta);
  }
}
void mission_structures::move(size_t id, int16_t delta) {
  auto &a{scene.actors.at(id)};
  auto const &members{scene.groups.at(a.group).actors};
  auto leader = members.end();
  for(auto i = members.begin(); i != members.end() && i - members.begin() < 4; ++i) {
    if(!combat.unit(*i).immobile && !combat.unit(*i).destroyed) {
      leader = i;
      break;
    }
  }
  if(leader == members.end()) {
    return;
  }
  auto pull{[&](size_t who)->ground_vehicle_state & {
    auto const &actor{scene.actors[who]};
    auto &v{vehicles[who]};
    v.position = actor.position;
    v.angles = {actor.pitch, actor.roll, actor.heading};
    return v;
  }};
  auto &v{pull(id)};
  auto lead = pull(*leader);
  auto original_angles = pull(members.front()).angles;
  auto publish{[&](ground_vehicle_state const &state){
    a.position = state.position;
    a.pitch = state.angles[0];
    a.roll = state.angles[1];
    a.heading = state.angles[2];
  }};
  move_vehicle(
      v, combat.model(id).root->header.radius,
      [&](ground_vehicle_state &state){
        if(*leader != id) {
          follow_vehicle(state, lead, original_angles, rules.formation_offset(id), delta);
          return;
        }
        int cursor = rules.group(a.group).cursor;
        auto next = rules.waypoint(a.group, cursor + 1);
        auto previous = rules.waypoint(a.group, cursor);
        if(!next || !previous) {
          control_vehicle(state, 0, 0, delta);
        } else if(drive_vehicle(state, *next, point_bearing(*next, *previous), 0, delta)) {
          rules.advance_route(a.group);
        }
      },
      [&](vec3<int32_t> const &p){return scene.ground.height_at(p[0], p[1]);},
      [&](ground_vehicle_state const &state){
        publish(state);
        return motion.vehicle_blocked(id);
      });
  publish(v);
  combat.refresh();
}
} // namespace earthsiege2

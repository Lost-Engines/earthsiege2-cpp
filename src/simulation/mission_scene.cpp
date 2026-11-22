#include "mission_scene.h"
#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <tuple>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"

namespace earthsiege2 {
namespace {

auto names(bytes data)->std::vector<std::string> {
  binary_reader file{data, "model names"};
  std::vector<std::string> result;
  while(file.remaining()) {
    auto const tail{data.subspan(file.position())};
    if(std::ranges::all_of(tail, [](uint8_t v){return v == 10 || v == 13 || v == 32 || v == 9;})) break;
    auto name{file.cstring()};
    if(!name.empty()) result.push_back(normalise_path(name));
  }
  return result;
}

} // anonymous namespace

auto mission_object_order(mission_scene const &scene)->std::vector<size_t> {
  std::vector<size_t> order(scene.actors.size());
  std::iota(order.begin(), order.end(), 0);
  std::ranges::stable_sort(order, [&](size_t a, size_t b){
    auto const &x{scene.actors[a]};
    auto const &y{scene.actors[b]};
    return std::tuple{x.kind, x.group == 0, x.roster} < std::tuple{y.kind, y.group == 0, y.roster};
  });
  return order;
}

scene_loader::scene_loader(resource_store const &r)
  : resources{r},
    materials{read_material_table(r.read("dat/mat0.dat"))},
    base_formations{read_base_formations(r.read("dat/bforms.dat"))},
    herc_formations{read_mobile_formations(r.read("dat/mforms.dat"), false)},
    flyer_formations{read_mobile_formations(r.read("dat/fforms.dat"), true)},
    structures{read_structure_types(r.read("dat/bases.dat"))},
    chassis{names(r.read("nam/mechs.nam"))},
    flyers{names(r.read("nam/flyers.nam"))} {}

auto scene_loader::shape(std::string const &key, size_t root)->model_part const & {
  auto it{models.find(key)};
  if(it == models.end()) it = models.emplace(key, read_model(resources.read(key))).first;
  return it->second.roots.at(root);
}

void scene_loader::identify(scene_actor &actor) {
  if(actor.kind == actor_kind::herc) {
    auto const &stem{chassis.at(actor.type)};
    auto const profile{read_chassis_profile(resources.read("dat/" + stem + ".dat"))};
    actor.model = "dts/" + stem + ".dts";
    static std::array<std::string, 7> const banks{"light", "medium", "heavy", "enemy", "apocatex", "razortex", "newhercs"};
    actor.bank = "dba/" + banks.at(profile.texture_group) + ".dba";
    actor.ride = profile.field(20) + (profile.field(78) ? 5000 : 0);
  } else if(actor.kind == actor_kind::flyer) {
    auto const &stem{flyers.at(actor.type)};
    actor.model = "dts/" + stem + ".dts";
    actor.bank = "dba/" + (stem == "skimmer" ? std::string{"enemy"} : stem) + ".dba";
  } else {
    auto const &type{structures.at(actor.type)};
    actor.destroyed = actor.condition == 0;
    actor.model = type.threads ? "dts/bases_an.dts" : "dgs/bases.dgs";
    actor.root = type.shape;
    actor.bank = std::string{"dba/"} + (type.vehicle ? actor.type == 52 ? "razortex" : "vehtex" : "basetex") + ".dba";
    if(!actor.condition) {
      if(type.hulk >= 0) {
        actor.model = "dgs/bhulks.dgs";
        actor.root = type.hulk;
      } else {
        for(auto const &c : type.components) {
          if(c.cell_sequence >= 0) actor.cells.push_back({c.cell_sequence, 1});
        }
      }
    }
  }
  actor.radius = shape(actor.model, actor.root).header.radius;
}

auto scene_loader::load(mission_script const &script, std::span<squad_member const> players)->mission_scene {
  int const zone{script.header[1]};
  auto const stem{std::string{"zone"} + std::to_string(zone)};
  auto const images{read_bitmaps(resources.read("dba/" + stem + ".dba"))};
  random_state random;
  mission_scene scene{terrain{resources.read("dat/" + stem + ".dat"), images.at(0), materials.materials, random}, script.header[0] * 2 + script.header[9], zone, {}, {}, random};
  std::map<std::pair<actor_kind, int16_t>, size_t> claims;
  auto const heading{[&](int ref){return wrap_word(script.table(mission_block::headings).at(ref).at(0) * 182);}};
  auto const &groups{script.table(mission_block::groups)};
  for(size_t gi{0}; gi < groups.size(); ++gi) {
    auto const &g{groups[gi]};
    scene_group group;
    if(g.size() != 78 || g[20] < 0 || g[20] > 2) throw std::runtime_error{"invalid mission group"};
    group.kind = static_cast<actor_kind>(g[20]);
    group.side = g[55];
    group.formation = g[21];
    group.deployment = g[56];
    std::copy_n(g.begin() + 45, 10, group.orders.begin());
    if(group.orders[0] >= 0) group.route = script.table(mission_block::orders).at(group.orders[0]).at(3);
    mission_record const empty;
    auto const &route{group.route >= 0 ? script.table(mission_block::routes).at(group.route) : empty};
    if(g[22] >= 0) {
      group.position = script.point(g[22]);
    } else if(!route.empty()) group.position = script.point(route.front());
    if(g[23] >= 0) {
      group.heading = heading(g[23]);
    } else if(route.size() > 1) {
      auto const first{script.point(route[0])};
      auto const second{script.point(route[1])};
      // Original Point3 bearing computes atan2(dy, dx), then subtracts a
      // quarter turn. Coincident points consequently yield -16384.
      group.heading = wrap_word(direction_angle(second[0] - first[0], second[1] - first[1]) - 16384);
    }
    group.source_position = group.position;
    base_formation const *base{group.kind == actor_kind::structure && group.formation >= 0 ? &base_formations.at(group.formation) : nullptr};
    if(base && g[0] && base->material >= 0) {
      int const tile{static_cast<int>(base->dimension) << 13};
      if(!tile) throw std::runtime_error{"empty mapped base formation"};
      group.position[0] = (group.position[0] & ~(tile - 1)) + base->anchor[0] * tile / 256;
      group.position[1] = (group.position[1] & ~(tile - 1)) + tile - base->anchor[1] * tile / 256;
    }
    auto const slots{gi ? size_t{20} : players.size()};
    for(size_t slot{0}; slot < slots; ++slot) {
      int16_t const ref{gi ? g[25 + slot] : static_cast<int16_t>(slot)};
      if(ref < 0) continue;
      auto const key{std::pair{group.kind, ref}};
      if(gi && claims.contains(key)) {
        auto const index{claims.at(key)};
        auto &actor{scene.actors[index]};
        actor.group = gi;
        actor.slot = slot;
        actor.side = group.side;
        actor.waiting = group.deployment >= 0;
        actor.memberships.push_back(gi);
        group.actors.push_back(index);
        continue;
      }
      scene_actor actor;
      actor.kind = group.kind;
      actor.group = gi;
      actor.slot = slot;
      actor.roster = ref;
      actor.side = group.side;
      actor.waiting = group.deployment >= 0;
      actor.memberships.push_back(gi);
      int position{-1};
      int angle{-1};
      if(!gi) {
        auto const &player{players[ref]};
        actor.type = player.chassis;
        actor.condition = player.condition[0];
        for(size_t w{0}; w < player.weapons.size(); ++w) {
          if(player.weapons[w] > 0) {
            actor.weapons.push_back({static_cast<int16_t>(w), player.weapons[w], player.condition[0], player.ammunition.at(w)});
          }
        }
      } else {
        auto const block{std::array{mission_block::hercs, mission_block::flyers, mission_block::bases}[g[20]]};
        auto const &row{script.table(block).at(ref)};
        if(actor.kind == actor_kind::herc) {
          actor.type = row.at(20);
          position = row.at(31);
          angle = row.at(32);
          actor.condition = row.at(66);
          for(int w{0}; w < 10; ++w) {
            if(row.at(21 + w) > 0) actor.weapons.push_back({static_cast<int16_t>(w), row.at(21 + w), actor.condition, row.at(53 + w)});
          }
        } else if(actor.kind == actor_kind::flyer) {
          actor.type = row.at(22);
          position = row.at(20);
          angle = row.at(21);
          actor.condition = row.at(45);
        } else {
          actor.type = row.at(0);
          position = row.at(1);
          angle = row.at(2);
          actor.condition = row.at(25);
        }
      }
      if(actor.type < 0) continue;
      identify(actor);
      actor.position = position >= 0 ? script.point(position) : group.position;
      actor.heading = angle >= 0 ? heading(angle) : group.heading;
      if(base && angle < 0 && slot) actor.heading = wrap_word(actor.heading + base->members.at(slot - 1).heading);
      if(actor.kind != actor_kind::flyer) actor.position[2] = scene.ground.height_at(actor.position[0], actor.position[1]) + actor.ride;
      if(position < 0 && slot) {
        vec3<int32_t> offset;
        if(base) {
          auto const &m{base->members.at(slot - 1)};
          offset = {m.x, m.y, 0};
        } else {
          offset = (actor.kind == actor_kind::flyer ? flyer_formations : herc_formations).at(group.formation).at(slot - 1);
        }
        auto const leader_angle{group.actors.empty() ? group.heading : scene.actors[group.actors.front()].heading};
        auto delta{rotate_vector(offset, rotation_transform({0, 0, leader_angle}))};
        delta[2] = offset[2];
        for(size_t axis{0}; axis < 3; ++axis) actor.position[axis] += delta[axis];
      }
      // Flyer_AttachToGroup supplies the fallback after formation placement.
      if(actor.kind == actor_kind::flyer && !actor.position[2]) actor.position[2] = 5000;
      if(actor.kind == actor_kind::structure) scene.ground.mark_footprint({actor.position[0], actor.position[1]}, actor.radius);
      if(gi) claims[key] = scene.actors.size();
      group.actors.push_back(scene.actors.size());
      scene.actors.push_back(std::move(actor));
    }
    if(base && g[0] && base->material >= 0 && !group.actors.empty()) {
      auto const &p{scene.actors[group.actors.front()].position};
      scene.ground.paint_pad({p[0], p[1]}, *base, materials.materials);
    }
    scene.groups.push_back(std::move(group));
  }
  scene.ground.flatten();
  // Sim_InitMissionSession stands every HERC on the final flattened terrain,
  // including undeployed roster entries and the Razor's authored ride height.
  for(auto &actor : scene.actors) {
    if(actor.kind != actor_kind::flyer) {
      actor.position[2] = scene.ground.height_at(actor.position[0], actor.position[1]) + actor.ride;
    }
  }
  return scene;
}

} // namespace earthsiege2

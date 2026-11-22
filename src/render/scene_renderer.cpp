#include "scene_renderer.h"
#include <algorithm>
#include <map>
#include <stdexcept>
#include "simulation/model_math.h"

namespace earthsiege2 {

struct scene_renderer::visual {
  std::unique_ptr<herc_model> herc;
  model_resource geometry;
  std::unique_ptr<model_instance> instance;
};

scene_renderer::scene_renderer(resource_store const &r, mission_scene const &scene)
    : resources{r},
      world{read_world_settings(r.read("wld/world" + std::to_string(scene.world) + ".wld"))},
      texture_banks{r, world.names[3]},
      palette_data{read_palette(r.read("dpl/world" + std::to_string(scene.world) + ".dpl"))},
      raster_palette{palette_data},
      shading{world, r.read("dat/shades.dat")},
      materials{read_material_table(r.read("dat/mat0.dat"))},
      ground_pages{read_bitmaps(r.read("dba/" + world.names[3] + ".dba"))},
      remap{r.read("rmp/world" + std::to_string(scene.world) + ".rmp")},
      structures{read_structure_types(r.read("dat/bases.dat"))} {
  binary_reader header{remap};
  shade_levels = header.integer<uint32_t>();
  fog_slices = header.integer<uint32_t>();
  remap = remap.subspan(8);
  if(!shade_levels || !fog_slices || remap.size() != static_cast<size_t>(shade_levels) * fog_slices * 256) {
    throw std::runtime_error{"invalid world colour-remapping table"};
  }
  for(auto const &actor : scene.actors) {
    visuals.push_back(make_visual(actor));
  }
}
auto scene_renderer::make_visual(scene_actor const &actor)->std::unique_ptr<visual> {
  auto v{std::make_unique<visual>()};
  if(actor.kind == actor_kind::herc) {
    auto const stem{actor.model.substr(4, actor.model.size() - 8)};
    v->herc = std::make_unique<herc_model>(resources, stem, actor.bank);
    v->herc->equip(actor.weapons);
  } else {
    v->geometry = read_model(resources.read(actor.model));
    auto &shape{v->geometry.roots.at(actor.root)};
    v->instance = std::make_unique<model_instance>(std::get<shape_part>(shape.content));
    // Four BASES_AN roots retain stale bone indices in their distant BSPs.
    // Retail reads beyond the pose array. Keep those planes in object space.
    auto const repair{[&](this auto const &self, model_part &part)->void {
      std::visit(
          [&](auto &value){
            if constexpr(std::is_same_v<std::decay_t<decltype(value)>, bsp_part>) {
              for(auto &node : value.nodes) {
                if(node.transform >= 0 &&
                   static_cast<size_t>(node.transform) >= v->instance->transforms().size()) {
                  node.transform = -1;
                }
              }
            }
            if constexpr(requires { value.children; }) {
              for(auto &child : value.children) {
                self(child);
              }
            }
          },
          part.content);
    }};
    repair(shape);
    for(auto const &[cell, frame] : actor.cells) {
      if(cell < 0 || static_cast<size_t>(cell) >= v->instance->cell_frames().size()) {
        throw std::runtime_error{"actor cell state outside model"};
      }
      v->instance->cell_frames()[cell] = frame;
    }
  }
  return v;
}
auto scene_renderer::replace_model(mission_scene const &scene, size_t id)->model_rig {
  auto const &actor{scene.actors.at(id)};
  auto replacement = make_visual(actor);
  auto &v{*replacement};
  model_rig rig;
  if(v.herc) {
    rig = {&v.herc->root(), &v.herc->instance(), &v.herc->profile()};
  } else {
    rig = {&v.geometry.roots.at(actor.root), v.instance.get(), nullptr};
  }
  visuals.at(id) = std::move(replacement);
  return rig;
}
void scene_renderer::weapon_cell(size_t actor, size_t slot, uint16_t frame, bool visible) {
  if(auto &h = visuals.at(actor)->herc) {
    h->weapon_cell(slot, frame, visible);
  }
}

scene_renderer::~scene_renderer() = default;
auto scene_renderer::rigs(mission_scene const &scene)->std::vector<model_rig> {
  if(scene.actors.size() != visuals.size()) {
    throw std::runtime_error{"model rig count differs from scene"};
  }
  std::vector<model_rig> result;
  for(size_t i{0}; i < visuals.size(); ++i) {
    auto &v{*visuals[i]};
    if(v.herc) {
      result.push_back({&v.herc->root(), &v.herc->instance(), &v.herc->profile()});
    } else {
      result.push_back({&v.geometry.roots.at(scene.actors[i].root), v.instance.get(), nullptr});
    }
  }
  return result;
}
auto scene_renderer::colours() const->palette const & {
  return palette_data;
}

auto scene_renderer::objects(mission_scene const &scene)->std::vector<scene_object> {
  if(scene.actors.size() != visuals.size()) {
    throw std::runtime_error{"scene renderer requires rebuilt visuals after actor creation"};
  }
  std::vector<scene_object> result;
  for(size_t i{0}; i < scene.actors.size(); ++i) {
    auto const &a{scene.actors[i]};
    scene_object o;
    o.id = i;
    o.position = a.position;
    o.radius = a.radius;
    o.waiting = a.waiting;
    switch(a.kind) {
    case actor_kind::herc:
      {
      o.pool = 2;
      o.tag = 7;
      auto const &h{*visuals[i]->herc};
      o.body_radius = h.profile().field(110);
      if(auto const node{h.camera_node()}) {
        o.aim_height = node->translation[2];
      }
      break;
    }
    case actor_kind::flyer:
      o.pool = 3;
      o.tag = 6;
      break;
    case actor_kind::structure:
      o.pool = 1;
      // Convoys share the structure pool but carry render tag 10. Only tag 5
      // raises its distance origin by the building aim point.
      o.tag = ground_vehicle_type(a.type) ? 10 : 5;
      o.body_radius = structures.at(a.type).hit_radius;
      o.aim_height = structures.at(a.type).aim_height;
      break;
    }
    result.push_back(o);
  }
  // The HERC pool allocates the authored roster before the player squad.
  // Group membership changes placement and allegiance, not pool creation order.
  std::ranges::stable_sort(result, [&](auto const &a, auto const &b){
    auto const &aa{scene.actors[a.id]};
    auto const &bb{scene.actors[b.id]};
    return std::tuple{a.pool, aa.group == 0, aa.roster} < std::tuple{b.pool, bb.group == 0, bb.roster};
  });
  return result;
}

void scene_renderer::draw_actor(framebuffer &target, scene_actor const &actor, size_t id,
                                model_view const &view, std::span<light const> lights) {
  auto &v{*visuals.at(id)};
  auto placement{rotation_transform({actor.pitch, actor.roll, actor.heading})};
  placement.translation = actor.position;
  model_environment const environment{palette_data, remap.subspan(fog_bias), lights, raster_palette.shade_ramps};
  try {
    if(v.herc) {
      v.herc->draw(object_renderer, target, placement, view, environment,
                   textures(actor.bank), textures("dba/wpntex.dba"));
    } else {
      object_renderer.draw(target, v.geometry.roots.at(actor.root), *v.instance, placement, view, environment,
                           textures(actor.bank));
    }
  } catch(std::exception const &error) {
    throw std::runtime_error{actor.model + " root " + std::to_string(actor.root) + ": " + error.what()};
  }
}

auto scene_renderer::draw(framebuffer &target, mission_scene const &scene, scene_view const &view,
                          std::span<scene_object const> extras, extra_draw const &draw_extra,
                          std::span<effect_light_source const> light_sources)->scene_render_counts {
  scene_render_counts counts;
  auto const surface{surface_of(scene.ground)};
  region.update(surface.columns, surface.rows, surface.cell_shift, surface.highest, view.position,
                view.angles, view.projection, view.bounds, view.detail);
  if(view.sky) {
    sky_view sky;
    sky.scale = view.projection.perspective_shift - 8;
    sky.projection_shift = view.projection.perspective_shift;
    sky.centre = view.projection.centre;
    sky.origin = view.canvas_origin;
    sky.pitch = view.angles[0];
    sky.roll = view.angles[1];
    sky.bounds = view.bounds;
    sky.regions = view.regions;
    draw_sky(target, world, sky);
  }
  scene_order_view order_view{
      surface.cell_shift, {static_cast<int32_t>(surface.columns), static_cast<int32_t>(surface.rows)},
      view.position, {},
      view.attached, region.radius << surface.cell_shift};
  if(!region.polygon.empty()) {
    auto const [xmin,
                xmax]{std::ranges::minmax_element(region.polygon, {}, [](auto const &p){return p[0];})};
    auto const [ymin,
                ymax]{std::ranges::minmax_element(region.polygon, {}, [](auto const &p){return p[1];})};
    order_view.cell_bounds = {(*xmin)[0], (*ymin)[1], (*xmax)[0], (*ymax)[1]};
  }
  auto entries{objects(scene)};
  entries.insert(entries.end(), extras.begin(), extras.end());
  auto const submitted{submit_scene(order_view, entries, [&](auto const &p){
    return terrain_face_visible(scene.ground, p, view.position);
  })};
  std::map<vec2<int32_t>, std::span<size_t const>> buckets;
  for(auto const &bucket : submitted.buckets) {
    buckets.emplace(bucket.cell, bucket.objects);
  }
  model_view object_view;
  auto camera{rotation_transform(view.angles)};
  camera.translation = view.position;
  object_view.camera = inverse_transform(camera);
  object_view.projection = view.projection;
  object_view.bounds = view.bounds;
  object_view.actor_detail.bias = 4 - std::min(view.herc_detail, 4u);
  auto draw_object{[&](size_t id, scene_entry const *entry = nullptr){
    // Render entries raise buildings and HERCs to their aim point. The
    // original uses that same centre for effect-light selection. Ground
    // shapes and no-cell objects bypass selection and retain the active list.
    auto lights = entry && !entry->ground
      ? effect_lights.select(light_sources, entry->position, entry->radius)
      : effect_lights.retained(light_sources);
    lights.insert(lights.begin(), sun[0]);
    object_view.detail.bias = id < scene.actors.size() && scene.actors[id].kind == actor_kind::herc
      ? std::array{2u, 2u, 1u, 1u, 0u}[std::min(view.herc_detail, 4u)]
      : id < scene.actors.size() ? 2 - std::min(view.structure_detail, 2u) : 0;
    if(id < scene.actors.size()) {
      draw_actor(target, scene.actors.at(id), id, object_view, lights);
    } else if(draw_extra) {
      draw_extra(id, object_renderer, target, object_view, {palette_data, remap.subspan(fog_bias), lights, raster_palette.shade_ramps});
    }
  }};
  auto const draw_bucket{[&](vec2<int32_t> const &cell){
    auto const it{buckets.find(cell)};
    if(it == buckets.end()) {
      return;
    }
    for(auto const &entry : order_cell(order_view, entries, it->second)) {
      auto const tag = std::ranges::find(entries, entry.id, &scene_object::id)->tag;
      // Ground shapes use the fog slice already installed by their terrain
      // cell. They bypass object shading and precede its sorted objects.
      if(!entry.ground) {
        shading.apply(raster_palette, tag, entry.distance, entry.radius);
        fog_bias = fog_slice(entry.distance, order_view.visibility, fog_slices) * shade_levels * 256;
      }
      draw_object(entry.id, &entry);
      ++counts.objects;
    }
    buckets.erase(it);
  }};
  auto const commands{terrain_commands(surface, view, region, materials.materials, shade_levels, fog_slices)};
  counts.terrain_polygons = commands.size();
  if(region.visible) {
    int const heading{view.angles[2] == -32768 ? 32767 : std::abs(view.angles[2])};
    auto const cells{terrain_cell_order(
        region.polygon, {view.position[0] >> surface.cell_shift, view.position[1] >> surface.cell_shift},
        heading > 8192 && heading < 24576)};
    size_t command{0};
    for(auto const &cell : cells) {
      auto const first{command};
      while(command < commands.size() && commands[command].cell == cell) {
        ++command;
      }
      if(command > first) {
        auto const batch{std::span{commands}.subspan(first, command - first)};
        if(view.terrain_textures) {
          ground_renderer.draw(target, batch, view, ground_pages, remap, &object_renderer.texture_state());
        } else {
          for(auto const &command : batch) {
            draw_untextured_terrain(target, command, view, palette_data, remap, shade_levels);
            // The native flat writer resets the structure ramps after resolving
            // this polygon's colour, affecting subsequent cells and objects.
            shading.apply(raster_palette, 7, 0, 0);
          }
        }
        fog_bias = batch.back().fog_bias;
      }
      draw_bucket(cell);
      ++counts.cells;
    }
    if(command != commands.size()) {
      throw std::runtime_error{"terrain commands disagree with cell traversal"};
    }
  }
  for(auto id : submitted.outside) {
    draw_object(id);
    ++counts.objects;
  }
  // The original always visits an external player's flying-HERC cell last.
  for(size_t id{0}; id < scene.actors.size(); ++id) {
    if(scene.actors[id].kind == actor_kind::herc && scene.actors[id].group == 0 &&
       scene.actors[id].slot == 0) {
      if(visuals[id]->herc->profile().field(78) && view.attached != id) {
        auto const cached{
            std::ranges::find_if(submitted.cached, [&](auto const &pair){return pair.first == id;})};
        if(cached != submitted.cached.end() && cached->second) {
          draw_bucket(*cached->second);
        }
      }
      break;
    }
  }
  return counts;
}

} // namespace earthsiege2

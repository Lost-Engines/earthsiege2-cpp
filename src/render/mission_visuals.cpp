#include "mission_visuals.h"
#include "simulation/ground_vehicle.h"
namespace earthsiege2 {
mission_visuals::mission_visuals(resource_store const &r)
    : flat_models{read_model(r.read("dts/flat2.dts"))} {}
auto mission_visuals::draw(framebuffer &target, scene_renderer &renderer, mission_scene const &scene,
                           mission_runtime &world, scene_view const &view)->scene_render_counts {
  world.prepare_draw();
  for(auto const &u : world.combat().ordered_units()) {
    if(auto h = world.combat().herc(u.id)) {
      for(size_t i = 0; i < h->firing.size(); ++i) {
        renderer.weapon_cell(u.id, h->mounts[i].slot, h->firing[i].cell, h->weapons[i].model_present);
  }
    }
      }
  struct item {
    int kind;
    size_t slot;
  };
  std::vector<item> items;
  std::vector<scene_object> objects;
  for(auto id : world.ordnance().entries()) {
    auto const &e = world.ordnance().entry(id);
    scene_object o;
    o.id = scene.actors.size() + items.size();
    o.pool = 4;
    o.tag = 3;
    std::visit(
        [&](auto const &s){
          o.position = s.position;
          if constexpr(!std::is_same_v<std::decay_t<decltype(s)>, beam_tracer>) {
            o.radius = world.ordnance().shape(e).header.radius;
          }
        },
        e.state);
    objects.push_back(o);
    items.push_back({false, id});
  }
  for(auto id = world.pods().oldest(); id; id = world.pods().newer(*id)) {
    auto const &p = world.pods().entry(*id).state;
    scene_object o;
    o.id = scene.actors.size() + items.size();
    o.pool = 9;
    o.tag = 0;
    o.position = p.position;
    o.radius = world.pods().shape(*id).header.radius;
    objects.push_back(o);
    items.push_back({true, *id});
  }
  auto ground = world.effects().ground_shapes();
  for(size_t i = 0; i < ground.size(); ++i) {
    auto &g = *ground[i];
    if(g.actor) {
      auto &shadows = world.motion().feet(*g.actor).shadows;
      if(g.shadow < shadows.size() && !shadows[g.shadow].cached) {
        auto &anchor = shadows[g.shadow];
        g.position = anchor.position;
        g.angles[2] = anchor.heading;
        anchor.cached = true;
      }
    }
    scene_object o;
    o.id = scene.actors.size() + items.size();
    o.pool = 0;
    o.tag = 9;
    o.position = g.position;
    o.radius = flat_models.roots.at(g.shape).header.radius;
    objects.push_back(o);
    items.push_back({3, i});
  }
  auto effects = world.effects().visuals();
  for(size_t i = 0; i < effects.size(); ++i) {
    auto const &e = effects[i];
    scene_object o;
    o.id = scene.actors.size() + items.size();
    o.pool = e.pool;
    o.tag = e.tag;
    o.position = e.placement.translation;
    o.radius = e.shape->header.radius;
    o.owner = e.owner;
    o.hidden = e.hidden && e.owner && e.owner == view.attached;
    objects.push_back(o);
    items.push_back({2, i});
  }
  return renderer.draw(
      target, scene, view, objects,
      [&](size_t id, model_renderer &models, framebuffer &frame, model_view const &camera,
          model_environment const &env){
        auto const &item = items.at(id - scene.actors.size());
        if(item.kind == 3) {
          auto &g = *ground.at(item.slot);
          auto const &part = flat_models.roots.at(g.shape);
          conform_to_terrain(g.position, g.angles, part.header.radius,
                             [&](auto const &p){ return scene.ground.height_at(p[0], p[1]); });
          auto placement = rotation_transform(g.angles);
          placement.translation = g.position;
          model_instance pose{std::get<shape_part>(part.content)};
          auto flat_view = camera;
          flat_view.fullbright_textures = true;
          models.draw(frame, part, pose, placement, flat_view, env, renderer.textures("dba/flat2.dba"));
        } else if(item.kind == 2) {
          auto const &e = effects.at(item.slot);
          model_instance pose{std::get<shape_part>(e.shape->content)};
          if(e.sequence >= 0) {
            pose.cell_frames()[e.sequence] = uint16_t(e.frame);
          }
          auto detail_view = camera;
          detail_view.detail.bias = e.detail_bias;
          models.draw(frame, *e.shape, pose, e.placement, detail_view, env, renderer.textures(e.bank));
        } else if(item.kind == 1) {
          auto const &p = world.pods().entry(item.slot).state;
          auto const &part = world.pods().shape(item.slot);
          model_instance pose{std::get<shape_part>(part.content)};
          if(p.landed && !pose.cell_frames().empty()) {
            pose.cell_frames()[0] = p.frame;
          }
          auto placement = rotation_transform({p.pitch, 0, p.heading});
          placement.translation = p.position;
          models.draw(frame, part, pose, placement, camera, env, renderer.textures("dba/impact.dba"));
        } else {
          auto const &e = world.ordnance().entry(item.slot);
          std::visit(
              [&](auto const &s){
                if constexpr(std::is_same_v<std::decay_t<decltype(s)>, beam_tracer>) {
                  auto bank = renderer.textures("dba/beamtex.dba");
                  draw_beam(frame, s, world.ordnance().beam(s.subtype), camera, *bank.atlas, bank.descriptors,
                            models.texture_state());
                } else {
                  auto const &part = world.ordnance().shape(e);
                  model_instance pose{std::get<shape_part>(part.content)};
                  for(size_t i = 0; i < s.cells.size(); ++i) {
                    pose.cell_frames()[i] = uint16_t(s.cells[i]);
                  }
                  auto placement = rotation_transform(s.angles);
                  placement.translation = s.position;
                  model_textures textures;
                  if constexpr(std::is_same_v<std::decay_t<decltype(s)>, bullet_state>) {
                    textures = renderer.textures("dba/bullets.dba");
                  }
                  models.draw(frame, part, pose, placement, camera, env, textures);
                }
              },
              e.state);
        }
      },
      world.effects().lights());
}
} // namespace earthsiege2

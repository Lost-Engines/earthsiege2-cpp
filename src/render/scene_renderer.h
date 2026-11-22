#pragma once
#include <memory>
#include "render/distance_shading.h"
#include "render/effect_lighting.h"
#include "render/scene_order.h"
#include "render/scene_textures.h"
#include "render/terrain_renderer.h"
#include "simulation/herc_model.h"
#include "simulation/mission_scene.h"
#include "simulation/model_rig.h"

namespace earthsiege2 {

struct scene_view : terrain_view {
  std::optional<size_t> attached;
  vec2<int32_t> canvas_origin{};
  unsigned int herc_detail{4};
  unsigned int structure_detail{2};
  bool sky{true};
  bool terrain_textures{true};
  raster_regions const *regions{nullptr};
};

struct scene_render_counts {
  size_t cells{0};
  size_t terrain_polygons{0};
  size_t objects{0};
};

class scene_renderer {
  struct visual;
  resource_store const &resources;
  world_settings world;
  scene_textures texture_banks;
  palette palette_data;
  palette raster_palette;
  distance_shading shading;
  material_table materials;
  std::vector<bitmap> ground_pages;
  bytes remap;
  unsigned int shade_levels{0};
  unsigned int fog_slices{0};
  std::vector<structure_type> structures;
  std::vector<std::unique_ptr<visual>> visuals;
  terrain_region region;
  terrain_renderer ground_renderer;
  model_renderer object_renderer;
  std::array<light, 1> sun{default_world_light()};
  unsigned int fog_bias{0};
  effect_lighting effect_lights;
  auto objects(mission_scene const &scene)->std::vector<scene_object>;
  auto make_visual(scene_actor const &actor)->std::unique_ptr<visual>;
  void draw_actor(framebuffer &target, scene_actor const &actor, size_t id, model_view const &view,
                  std::span<light const> lights);

public:
  scene_renderer(resource_store const &resources, mission_scene const &scene);
  ~scene_renderer();
  scene_renderer(scene_renderer const &) = delete;
  auto operator=(scene_renderer const &)->scene_renderer & = delete;
  auto rigs(mission_scene const &scene)->std::vector<model_rig>;
  auto replace_model(mission_scene const &scene, size_t id)->model_rig;
  void weapon_cell(size_t actor, size_t slot, uint16_t frame, bool visible = true);
  auto colours() const->palette const &;
  auto textures(std::string const &name)->model_textures {
    return texture_banks.get(name);
  }
  using extra_draw = std::function<void(size_t, model_renderer &, framebuffer &, model_view const &,
                                        model_environment const &)>;
  auto draw(framebuffer &target, mission_scene const &scene, scene_view const &view,
            std::span<scene_object const> extras = {}, extra_draw const &draw_extra = {},
            std::span<effect_light_source const> lights = {})->scene_render_counts;
};

} // namespace earthsiege2

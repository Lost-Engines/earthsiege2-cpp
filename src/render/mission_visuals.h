#pragma once
#include "render/beam_renderer.h"
#include "render/scene_renderer.h"
#include "simulation/mission_runtime.h"
namespace earthsiege2 {
class mission_visuals {
  struct bank {
    texture_atlas atlas;
    std::vector<bitmap> images;
    std::vector<texture_descriptor> frames;
  };
  resource_store const &resources;
  std::map<std::string, bank, std::less<>> effect_banks;
  auto textures(std::string const &name) -> model_textures;
  model_resource flat_models;
  texture_atlas bullet_atlas;
  std::vector<bitmap> bullet_images;
  std::vector<texture_descriptor> bullet_frames;
  texture_atlas pod_atlas;
  std::vector<bitmap> pod_images;
  std::vector<texture_descriptor> pod_frames;
  texture_atlas beam_atlas;
  std::vector<bitmap> beam_images;
  std::vector<texture_descriptor> beam_frames;

public:
  explicit mission_visuals(resource_store const &resources);
  auto draw(framebuffer &target, scene_renderer &renderer, mission_scene const &scene, mission_runtime &world,
            scene_view const &view) -> scene_render_counts;
};
} // namespace earthsiege2

#pragma once
#include "render/beam_renderer.h"
#include "render/scene_renderer.h"
#include "simulation/mission_runtime.h"
namespace earthsiege2 {
class mission_visuals {
  model_resource flat_models;

public:
  explicit mission_visuals(resource_store const &resources);
  auto draw(framebuffer &target, scene_renderer &renderer, mission_scene const &scene, mission_runtime &world,
            scene_view const &view) -> scene_render_counts;
};
} // namespace earthsiege2

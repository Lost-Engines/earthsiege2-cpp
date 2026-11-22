#pragma once
#include "render/model_lighting.h"
#include "render/model_traversal.h"
#include "render/projection.h"
#include "render/texture_atlas.h"
#include "render/texture_raster.h"
#include "simulation/model_instance.h"

namespace earthsiege2 {

struct model_view {
  model_transform camera;
  camera_projection projection;
  rectangle bounds{0, 0, 319, 239};
  model_detail detail;
  model_detail actor_detail{8, 2000, 0};
  int texture_mode{1};
  bool perspective_textures{false};
  bool fullbright_textures{false};
};

struct model_textures {
  texture_atlas const *atlas{nullptr};
  std::span<texture_descriptor const> descriptors;
  std::span<bitmap const> bitmaps;
};

struct model_attachment {
  int16_t part{0};
  model_part const *geometry{nullptr};
  model_textures textures;
  std::span<uint16_t const> cells;
};

struct model_environment {
  palette const &colours;
  bytes remap;
  std::span<light const> lights;
  // The original keeps mutable raster ramps separate from the palette ramps.
  std::span<std::vector<uint16_t> const> raster_ramps{};
};

class model_renderer {
private:
  texture_workspace workspace;
  std::array<vec3<int32_t>, 4> texture_points{};

public:
  auto texture_state()->texture_workspace & {
    return workspace;
  }
  void draw(framebuffer &target, model_part const &model, model_instance const &instance,
            model_transform const &placement, model_view const &view, model_environment const &environment,
            model_textures const &textures = {}, std::span<model_attachment const> attachments = {});
};

} // namespace earthsiege2

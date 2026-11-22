#pragma once
#include "render/terrain_region.h"
#include "render/texture_raster.h"
#include "simulation/terrain.h"

namespace earthsiege2 {

struct terrain_surface {
  unsigned int columns{0};
  unsigned int rows{0};
  unsigned int cell_shift{0};
  int32_t height_scale{0};
  int32_t highest{0};
  std::span<terrain_cell const> cells;
};

auto surface_of(terrain const &ground)->terrain_surface;

struct terrain_view {
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
  camera_projection projection;
  rectangle bounds{0, 0, 319, 239};
  unsigned int detail{2};
};

struct terrain_command {
  vec2<int32_t> cell{};
  std::vector<vec3<int32_t>> points;
  std::vector<vec2<int32_t>> uv;
  uint32_t texture{0};
  uint32_t fog_bias{0};
  uint8_t shade{0};
  bool perspective{false};
  bool quadratic{false};
  auto operator==(terrain_command const &) const->bool = default;
};

/// Ground commands retain the original cell order for interleaving scene objects.
auto terrain_commands(terrain_surface const &ground, terrain_view const &view, terrain_region const &region,
                      std::span<terrain_material const> materials, unsigned int shade_levels,
                      unsigned int fog_slices)->std::vector<terrain_command>;

void draw_untextured_terrain(framebuffer &target, terrain_command const &command, terrain_view const &view,
                             palette const &colours, bytes remap, unsigned int shade_levels);

class terrain_renderer {
  texture_workspace workspace;

public:
  void draw(framebuffer &target, std::span<terrain_command const> commands, terrain_view const &view,
            std::span<bitmap const> pages, bytes remap, texture_workspace *shared_workspace = nullptr);
};

} // namespace earthsiege2

#include "terrain_renderer.h"
#include <algorithm>
#include <stdexcept>
#include "render/environment.h"
#include "render/polygon_raster.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"

namespace earthsiege2 {

auto surface_of(terrain const &ground)->terrain_surface {
  return {ground.width(), ground.height(), ground.cell_shift(),
          ground.height_scale(), ground.highest_height(), ground.surface_data()};
}

auto terrain_commands(terrain_surface const &ground, terrain_view const &view, terrain_region const &region,
                      std::span<terrain_material const> materials, unsigned int shade_levels,
                      unsigned int fog_slices)->std::vector<terrain_command> {
  std::vector<terrain_command> commands;
  if(!region.visible) {
    return commands;
  }
  if(ground.cells.size() != static_cast<size_t>(ground.columns) * ground.rows) {
    throw std::invalid_argument{"terrain cell count differs"};
  }
  int const heading{view.angles[2] == -32768 ? 32767 : std::abs(view.angles[2])};
  auto const cells{terrain_cell_order(
      region.polygon, {view.position[0] >> ground.cell_shift, view.position[1] >> ground.cell_shift},
      heading > 8192 && heading < 24576)};
  auto const camera{inverse_transform(rotation_transform(view.angles))};
  auto const up{rotate_vector({0, 0, 65536}, camera)};
  std::array<vec3<int32_t>, 256> height_offsets;
  for(size_t i{0}; i < height_offsets.size(); ++i) {
    for(size_t axis{0}; axis < 3; ++axis) {
      height_offsets[i][axis] = fixed_multiply(up[axis], static_cast<int32_t>(i) * ground.height_scale, 16);
    }
  }
  static std::array<vec2<int32_t>, 4> constexpr corners{{{0, 0}, {0, 1}, {1, 1}, {1, 0}}};
  for(auto const &cell : cells) {
    int const x{cell[0]};
    int const y{cell[1]};
    if(x < 0 || y < 0 || static_cast<unsigned int>(x + 1) >= ground.columns ||
       static_cast<unsigned int>(y + 1) >= ground.rows) {
      continue;
    }
    auto const &surface{ground.cells[y * ground.columns + x]};
    if(surface.material >= materials.size()) {
      throw std::runtime_error{"terrain material outside table"};
    }
    auto const &material{materials[surface.material]};
    std::array<vec3<int32_t>, 4> points;
    for(size_t i{0}; i < corners.size(); ++i) {
      auto const px{x + corners[i][0]};
      auto const py{y + corners[i][1]};
      auto const &height{height_offsets[ground.cells[py * ground.columns + px].height]};
      for(size_t axis{0}; axis < 3; ++axis) {
        points[i][axis] = wrap_long(static_cast<int64_t>(region.origin[axis]) +
                                    static_cast<int64_t>(region.step_x[axis]) * px +
                                    static_cast<int64_t>(region.step_y[axis]) * py + height[axis]);
      }
    }
    int32_t const nearest{std::min({points[0][1], points[1][1], points[2][1], points[3][1]})};
    auto const bias{fog_slice(nearest, region.radius << ground.cell_shift, fog_slices) * shade_levels * 256};
    std::array<vec2<int32_t>, 4> uv;
    if(!material.block_shift) {
      uv = {{{0, 0}, {0, 255}, {255, 255}, {255, 0}}};
    } else {
      int const step{static_cast<int>(ground.cell_shift) + material.block_shift - 13};
      if(step < 0 || step > 20) {
        throw std::runtime_error{"invalid terrain texture scale"};
      }
      int const u{(x << step) & 255};
      int const v{(y << step) & 255};
      int const span{1 << step};
      uv = {{{u, -v}, {u, -v - span}, {u + span, -v - span}, {u + span, -v}}};
    }
    auto const visible{[&](vec3<int16_t> const &normal, int corner){
      auto const wx{(x + corners[corner][0]) << ground.cell_shift},
          wy{(y + corners[corner][1]) << ground.cell_shift};
      auto const wz{ground.cells[(y + corners[corner][1]) * ground.columns + x + corners[corner][0]].height *
                    ground.height_scale};
      int64_t const dot{static_cast<int64_t>(normal[0]) * (view.position[0] - wx) +
                        static_cast<int64_t>(normal[1]) * (view.position[1] - wy) +
                        static_cast<int64_t>(normal[2]) * (view.position[2] - wz)};
      return wrap_long(dot) > 0;
    }};
    auto const emit{[&](std::initializer_list<size_t> ring, uint8_t shade){
      terrain_command command;
      command.cell = cell;
      command.texture = material.frame;
      command.fog_bias = bias;
      command.shade = shade;
      command.perspective = nearest < 40000;
      command.quadratic = nearest > 25000;
      for(auto i : ring) {
        command.points.push_back(points[i]);
        command.uv.push_back(uv[i]);
      }
      commands.push_back(std::move(command));
    }};
    // The retail draw chooses the diagonal from transformed heights, not from
    // the stored collision diagonal. Rounding and an inverted view can matter.
    auto const diagonal{
        wrap_long(static_cast<int64_t>(points[0][2]) + points[2][2] - points[1][2] - points[3][2])};
    if(visible(surface.near_normal, 0)) {
      if(!diagonal) {
        emit({0, 1, 2, 3}, surface.near_shade);
      } else if(diagonal > 0) {
        emit({0, 1, 3}, surface.near_shade);
      } else {
        emit({0, 1, 2}, surface.near_shade);
      }
    }
    if(diagonal && visible(surface.far_normal, 2)) {
      if(diagonal > 0) {
        emit({1, 2, 3}, surface.far_shade);
      } else {
        emit({0, 2, 3}, surface.far_shade);
      }
    }
  }
  return commands;
}

void draw_untextured_terrain(framebuffer &target, terrain_command const &command, terrain_view const &view,
                             palette const &colours, bytes remap, unsigned int shade_levels) {
  auto const &ramp{colours.shade_ramps.at(2)};
  auto index = ramp.at((size_t(command.shade) * ramp.size()) >> 8);
  auto colour = remap.at(command.fog_bias + ((75 * (shade_levels - 1)) >> 8) * 256 + index);
  std::vector<camera_vertex> vertices;
  for(auto const &p : command.points) {
    vertices.push_back({p, {}, 0});
  }
  auto projected = project_polygon(vertices, view.projection, projection_source::model);
  std::vector<vec2<int32_t>> points;
  for(auto const &p : projected) {
    points.push_back(p.position);
  }
  draw_solid_polygon(target, points, view.bounds, colour, polygon_winding::detect);
}

void terrain_renderer::draw(framebuffer &target, std::span<terrain_command const> commands,
                            terrain_view const &view, std::span<bitmap const> pages, bytes remap,
                            texture_workspace *shared_workspace) {
  auto &state{shared_workspace ? *shared_workspace : workspace};
  texture_view const projection{view.projection.perspective_shift, view.projection.near_distance,
                                view.projection.centre, view.bounds};
  for(auto const &command : commands) {
    if(command.texture >= pages.size()) {
      throw std::runtime_error{"terrain texture outside bank"};
    }
    auto const &page{pages[command.texture]};
    if(page.width != 256 || page.height != 256) {
      throw std::runtime_error{"terrain texture is not a 256-square page"};
    }
    if(command.fog_bias >= remap.size()) {
      throw std::runtime_error{"terrain fog slice outside remap"};
    }
    std::vector<uint8_t> shades(command.points.size(), command.shade);
    auto const vertices{
        project_texture(command.points, command.uv, shades, projection, 1, command.perspective)};
    texture_style const style{1, command.shade, false, command.quadratic};
    auto const ramp{remap.subspan(command.fog_bias)};
    if(command.perspective) {
      draw_perspective_texture(target, vertices, page.pixels, ramp, view.bounds, style, state);
    } else {
      draw_linear_texture(target, vertices, page.pixels, ramp, view.bounds, style, state);
    }
  }
}

} // namespace earthsiege2

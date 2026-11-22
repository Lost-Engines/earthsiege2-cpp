#include "model_renderer.h"
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include "model_bounds.h"
#include "render/bitmap_raster.h"
#include "render/gouraud_raster.h"
#include "render/line_raster.h"
#include "render/polygon_raster.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"

namespace earthsiege2 {
namespace {

auto packed(material_slot const &m)->uint32_t {
  return static_cast<uint16_t>(m.value) | static_cast<uint32_t>(m.flags) << 16;
}

class drawing {
  framebuffer &target;
  model_instance const &instance;
  model_transform const &placement;
  model_view const &view;
  model_environment const &environment;
  model_textures const *textures;
  std::span<uint16_t const> cells;
  std::span<model_attachment const> attachments;
  bool in_attachment{false};
  texture_workspace &workspace;
  std::array<vec3<int32_t>, 4> &texture_points;
  std::vector<light> local_lights;
  std::vector<std::optional<light>> saved_light;
  int current_node{-1};

  struct part_context {
    model_transform camera;
    vec3<int32_t> eye;
  };

  void transform_lights(model_transform const &world) {
    local_lights.clear();
    auto const inverse{inverse_transform(world)};
    for(auto const &source : environment.lights) local_lights.push_back(transform_light(source, inverse));
  }

  auto context(int node)->part_context {
    auto world{placement};
    if(node >= 0) {
      if(static_cast<size_t>(node) >= instance.transforms().size()) throw std::out_of_range{"model node exceeds pose array"};
      world = compose_transforms(instance.transforms()[node], placement);
    }
    if(node != current_node) {
      auto &saved{saved_light.at(static_cast<size_t>(node + 1))};
      if(saved) {
        if(!local_lights.empty()) local_lights[0] = *saved;
      } else {
        transform_lights(world);
        saved = local_lights.empty() ? light{} : local_lights[0];
      }
      current_node = node;
    }
    auto const camera{compose_transforms(world, view.camera)};
    return {camera, inverse_transform(camera).translation};
  }

  auto ramp(uint32_t value, bool raster) const->std::span<uint16_t const> {
    auto const ramps{raster && !environment.raster_ramps.empty() ? environment.raster_ramps : std::span{environment.colours.shade_ramps}};
    if(ramps.empty()) throw std::runtime_error{"missing model colour ramps"};
    size_t index{value & 255};
    if(index >= ramps.size()) index = 0;
    return ramps[index];
  }

  auto ramp_colour(uint32_t value, uint8_t intensity, bool raster = false) const->uint8_t {
    auto const values{ramp(value, raster)};
    if(values.empty()) throw std::runtime_error{"empty material ramp"};
    return static_cast<uint8_t>(values[(intensity * values.size()) >> 8]);
  }

  auto flat_colour(uint32_t value, uint8_t intensity, bool shaded) const->uint8_t {
    auto const index{shaded ? ramp_colour(value, intensity) : static_cast<uint8_t>(value)};
    if(environment.remap.size() < 8192) throw std::invalid_argument{"model draw requires 32 palette translation rows"};
    return environment.remap[15 * 256 + index];
  }

  void flat(std::span<projected_vertex const> vertices, uint8_t colour, bool outline = false) {
    std::vector<vec2<int32_t>> points;
    for(auto const &v : vertices) points.push_back(v.position);
    if(points.size() == 1) {
      if(view.bounds.contains(points[0][0], points[0][1])) target.pixel(points[0][0], points[0][1], colour);
    } else if(points.size() == 2 || outline) {
      for(size_t i{1}; i < points.size(); ++i) draw_line(target, points[i], points[i - 1], view.bounds, colour);
      if(points.size() > 2) draw_line(target, points.front(), points.back(), view.bounds, colour);
    } else if(!points.empty()) draw_solid_polygon(target, points, view.bounds, colour, polygon_winding::preserve);
  }

  void surface(model_mesh const &mesh, model_polygon const &polygon, part_context const &part) {
    if(!polygon.material) return;
    auto const &material{mesh.materials.at(*polygon.material)};
    auto normal{mesh.points.at(polygon.normal)};
    auto const &centre{mesh.points.at(polygon.centre)};
    int64_t facing{0};
    for(size_t i{0}; i < 3; ++i) facing += static_cast<int64_t>(normal[i]) * wrap_long(static_cast<int64_t>(part.eye[i]) - centre[i]);
    bool back{view.projection.perspective_shift ? wrap_long(facing) <= 0 : rotate_vector(vector_cast<int32_t>(normal), part.camera)[1] >= 0};
    bool const textured{polygon.kind == model_kind::textured_polygon};
    if(textured && packed(material.front_fill) == 0xffffffffU) back = true;
    auto const fill{packed(back ? material.back_fill : material.front_fill)};
    auto const line{packed(back ? material.back_line : material.front_line)};
    if(textured ? fill == 0xffffffffU : fill >> 24 == 20 && line >> 24 == 20) return;
    if(back) {
      for(auto &v : normal) v = wrap_word(-static_cast<int>(v));
    }
    auto const intensity{static_cast<uint8_t>(light_intensity(local_lights, vector_cast<int32_t>(centre), normal))};
    bool const gouraud{polygon.normal_list.has_value()};
    bool const shaded{polygon.kind == model_kind::shaded_polygon || polygon.kind == model_kind::aliased_shaded_polygon};
    auto const point_index{[&](unsigned int index){return mesh.indices.empty() ? index : mesh.indices.at(index);}};
    if(textured) {
      if(!textures->atlas || fill >= textures->descriptors.size() || polygon.vertex_count > 4) throw std::out_of_range{"model texture descriptor"};
      auto const &descriptor{textures->descriptors[fill]};
      std::array<vec2<int32_t>, 4> uv{{{descriptor.left, descriptor.top}, {descriptor.right, descriptor.top}, {descriptor.right, descriptor.bottom}, {descriptor.left, descriptor.bottom}}};
      for(size_t i{0}; i < polygon.vertex_count; ++i) texture_points[i] = vector_cast<int32_t>(mesh.points.at(point_index(polygon.vertex_list + i)));
      if(back) {
        std::swap(texture_points[1], texture_points[3]);
        std::swap(uv[1], uv[3]);
      }
      std::vector<vec3<int32_t>> points;
      for(size_t i{0}; i < polygon.vertex_count; ++i) points.push_back(transform_point(texture_points[i], part.camera));
      // ES2's optional mode 2 fabricates a corner gradient from the face light;
      // a textured polygon has no vertex-normal list of its own.
      std::array<uint8_t, 4> shades{intensity, static_cast<uint8_t>(std::min(255, intensity + (intensity >> 1))), intensity, static_cast<uint8_t>(intensity >> 1)};
      int const mode{textures->descriptors.empty() || view.fullbright_textures ? 0 : view.texture_mode};
      if(mode != 2) shades.fill(intensity);
      texture_view const projection{view.projection.perspective_shift, view.projection.near_distance, view.projection.centre, view.bounds};
      auto const vertices{project_texture(points, std::span{uv}.first(points.size()), std::span{shades}.first(points.size()), projection, mode, view.perspective_textures)};
      texture_style const style{
        .mode{mode},
        .shade{intensity},
        .transparent{descriptor.transparent}
      };
      if(view.perspective_textures) {
        draw_perspective_texture(target, vertices, textures->atlas->page(descriptor.page), environment.remap, view.bounds, style, workspace);
      } else {
        draw_linear_texture(target, vertices, textures->atlas->page(descriptor.page), environment.remap, view.bounds, style, workspace);
      }
      return;
    }
    std::vector<camera_vertex> vertices;
    for(size_t i{0}; i < polygon.vertex_count; ++i) {
      auto const &point{mesh.points.at(point_index(polygon.vertex_list + i))};
      camera_vertex v{
        .position{transform_point(vector_cast<int32_t>(point), part.camera)},
        .texture{},
        .shade{}
      };
      if(gouraud) {
        auto n{mesh.points.at(point_index(*polygon.normal_list + i))};
        if(back) {
          for(auto &component : n) component = wrap_word(-static_cast<int>(component));
        }
        v.shade = static_cast<uint8_t>(light_intensity(local_lights, vector_cast<int32_t>(point), n));
      }
      vertices.push_back(v);
    }
    auto projected{project_polygon(vertices, view.projection, projection_source::model)};
    if(projected.empty()) return;
    if(back && projected.size() > 2) {
      for(size_t i{0}; i < projected.size() / 2; ++i) std::swap(projected[i].position, projected[projected.size() - 1 - i].position);
    }
    auto const fill_colour{flat_colour(fill, intensity, shaded)};
    auto const line_colour{flat_colour(line, intensity, shaded)};
    if(gouraud && projected.size() >= 3) {
      for(size_t i{2}; i < projected.size(); ++i) {
        std::array<vec2<int32_t>, 3> points{projected[0].position, projected[i - 1].position, projected[i].position};
        std::array<uint8_t, 3> colours{ramp_colour(fill, projected[0].shade, true), ramp_colour(fill, projected[i - 1].shade, true), ramp_colour(fill, projected[i].shade, true)};
        draw_gouraud_triangle(target, points, colours, view.bounds);
      }
    } else if(fill >> 24 != 20) flat(projected, fill_colour);
    if(line >> 24 != 20 && line_colour != fill_colour) flat(projected, line_colour, true);
  }

  void billboard(part_header const &header, billboard_part const &source, part_context const &part) {
    if(source.bitmap >= textures->bitmaps.size()) throw std::out_of_range{"billboard bitmap " + std::to_string(source.bitmap) + " exceeds bank of " + std::to_string(textures->bitmaps.size()) + " frames"};
    auto const &image{textures->bitmaps[source.bitmap]};
    auto const centre{transform_point(vector_cast<int32_t>(header.centre), part.camera)};
    if(centre[1] <= view.projection.near_distance) return;
    auto const project{[&](vec3<int32_t> p){
      if(!p[1]) p[1] = 1;
      auto const factor{int64_t{1} << view.projection.perspective_shift};
      return vec2<int32_t>{wrap_long(p[0] * factor) / p[1], wrap_long(p[2] * factor) / p[1]};
    }};
    auto const xy{project(centre)};
    if(std::abs(static_cast<int64_t>(xy[0])) > 1000 || std::abs(static_cast<int64_t>(xy[1])) > 1000) return;
    int32_t const scale{wrap_long(static_cast<int64_t>(header.radius) * 4 * (int64_t{1} << view.projection.perspective_shift)) / centre[1]};
    vec2<int32_t> const anchor{view.projection.centre[0] + xy[0], view.projection.centre[1] - xy[1]};
    auto const a{transform_point({0, 0, 0}, part.camera)};
    auto const b{transform_point({0, 0, 2048}, part.camera)};
    auto const length{fast_distance_2d(b[0] - a[0], b[2] - a[2])};
    auto const pa{project(a)};
    auto const pb{project(b)};
    auto const dx{pb[0] - pa[0]};
    auto const dy{pb[1] - pa[1]};
    int16_t const angle{dx ? wrap_word(direction_angle(-dx, dy) + 0xc000) : int16_t{0}};
    auto const rotate{[&](vec2<int32_t> p){
      auto const cosine{model_cosine(angle)};
      auto const sine{model_cosine(static_cast<int32_t>(angle) - 16384)};
      return vec2<int32_t>{wrap_long((static_cast<int64_t>(p[0]) * cosine - static_cast<int64_t>(p[1]) * sine + 8192) >> 14),
                           wrap_long((static_cast<int64_t>(p[0]) * sine + static_cast<int64_t>(p[1]) * cosine + 8192) >> 14)};
    }};
    int32_t const width{static_cast<int32_t>(image.width)};
    int32_t const height{static_cast<int32_t>(image.height)};
    auto const adjusted{width + wrap_long(static_cast<int64_t>(height - width) * length) / 2048};
    auto const ox{fixed_multiply(wrap_word(scale), source.offset[0], 8)};
    auto const oy{fixed_multiply(wrap_word(scale), (static_cast<uint8_t>(source.offset[1]) * adjusted / height) & 255, 8)};
    auto const offset{rotate({-ox, -oy})};
    vec2<int32_t> const position{anchor[0] + offset[0], anchor[1] + offset[1]};
    vec2<int32_t> const size{fixed_multiply(scale, width, 8), fixed_multiply(scale, adjusted, 8)};
    std::array<vec2<int32_t>, 4> points{{{0, 0}, {size[0], 0}, size, {0, size[1]}}};
    for(auto &p : points) {
      p = rotate(p);
      for(size_t axis{0}; axis < 2; ++axis) p[axis] += position[axis];
    }
    std::array<vec2<int32_t>, 4> const coordinates{{{0, 0}, {width - 1, 0}, {width - 1, height - 1}, {0, height - 1}}};
    draw_bitmap_polygon(target, points, coordinates, image, view.bounds);
  }

  void mesh(model_mesh const &value, part_context const &part) {
    if(value.bsp.empty()) {
      for(auto const &polygon : value.polygons) surface(value, polygon, part);
      return;
    }
    auto const visit{[&](this auto const &self, int16_t reference, size_t depth)->void {
      if(reference < 0) return;
      if(reference & 0x4000) {
        surface(value, value.polygons.at(reference & 0x3fff), part);
        return;
      }
      if(depth > value.bsp.size()) throw std::runtime_error{"cyclic mesh BSP"};
      auto const &node{value.bsp.at(static_cast<size_t>(reference))};
      auto const &polygon{value.polygons.at(node.polygon)};
      auto const &normal{value.points.at(polygon.normal)};
      int64_t distance{-static_cast<int64_t>(node.constant)};
      for(size_t i{0}; i < 3; ++i) distance += static_cast<int64_t>(normal[i]) * part.eye[i];
      bool const front{wrap_long(distance) < 0};
      self(front ? node.front : node.back, depth + 1);
      surface(value, polygon, part);
      self(front ? node.back : node.front, depth + 1);
    }};
    visit(0, 0);
  }

public:
  drawing(framebuffer &target, model_instance const &instance, model_transform const &placement, model_view const &view,
          model_environment const &environment, model_textures const &textures, texture_workspace &workspace, std::array<vec3<int32_t>, 4> &texture_points, std::span<model_attachment const> attachments)
    :
    target{target},
      instance{instance},
      placement{placement},
      view{view},
      environment{environment},
      textures{&textures},
      cells{instance.cell_frames()},
      attachments{attachments},
    workspace{workspace},
      texture_points{texture_points},
      saved_light(instance.transforms().size() + 1) {
    transform_lights(placement);
    saved_light[0] = local_lights.empty() ? light{} : local_lights[0];
  }

  void part(model_part const &source) {
    if(!in_attachment) {
      auto const attachment{std::ranges::find(attachments, source.header.id, &model_attachment::part)};
      if(attachment != attachments.end()) {
        if(attachment->geometry) {
          auto const previous_node{current_node};
          auto const previous_light{local_lights.empty() ? light{} : local_lights[0]};
          auto const previous_textures{textures};
          auto const previous_cells{cells};
          context(source.header.transform);
          textures = &attachment->textures;
          cells = attachment->cells;
          in_attachment = true;
          for(auto const &child : std::get<shape_part>(attachment->geometry->content).children) part(child);
          in_attachment = false;
          textures = previous_textures;
          cells = previous_cells;
          current_node = previous_node;
          if(!local_lights.empty()) local_lights[0] = previous_light;
        }
        return;
      }
    }
    if(source.kind == model_kind::null) return;
    auto const current{context(source.header.transform)};
    std::visit([&](auto const &value){
      using type = std::decay_t<decltype(value)>;
      if constexpr(std::is_same_v<type, model_mesh>) {
        mesh(value, current);
      } else if constexpr(std::is_same_v<type, bsp_part>) {
        for(auto index : bsp_draw_order(value, current.eye, instance.transforms())) part(value.children.at(index));
      } else if constexpr(std::is_same_v<type, detail_part>) {
        auto detail{view.detail};
        detail.projection_shift = view.projection.perspective_shift;
        part(value.children.at(detail_draw_index(value, source.header.radius, current.eye, detail)));
      } else if constexpr(std::is_same_v<type, cell_part>) {
        part(value.children.at(cell_draw_index(value, cells)));
      } else if constexpr(std::is_same_v<type, part_list> || std::is_same_v<type, shape_part>) {
        for(auto const &child : value.children) part(child);
      } else if constexpr(std::is_same_v<type, billboard_part>) {
        billboard(source.header, value, current);
      }
    }, source.content);
  }
};

} // anonymous namespace

void model_renderer::draw(framebuffer &target, model_part const &model, model_instance const &instance, model_transform const &placement,
                          model_view const &view, model_environment const &environment, model_textures const &textures, std::span<model_attachment const> attachments) {
  auto camera = compose_transforms(placement, view.camera);
  auto centre = transform_point(vector_cast<int32_t>(model.header.centre), camera);
  if(!model_visibility(centre, model.header.radius, view.projection, view.bounds)) return;
  drawing{target, instance, placement, view, environment, textures, workspace, texture_points, attachments}.part(model);
}

} // namespace earthsiege2

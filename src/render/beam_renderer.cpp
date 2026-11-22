#include "beam_renderer.h"
#include <algorithm>
#include "render/polygon_raster.h"
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto beam_ribbon(vec3<int32_t> a, vec3<int32_t> b, int16_t width, camera_projection const &view,
                 texture_descriptor const &frame)->std::vector<texture_vertex> {
  auto near = view.near_distance;
  if(a[1] < near && b[1] < near) {
    return {};
  }
  auto clip{[&](vec3<int32_t> &p, vec3<int32_t> const &q){
    auto fraction = wrap_long((int64_t(near) - p[1]) * 65536 / (int64_t(q[1]) - p[1]));
    for(size_t axis : {0u, 2u}) {
      p[axis] =
          wrap_long(int64_t(p[axis]) + fixed_multiply(wrap_long(int64_t(q[axis]) - p[axis]), fraction, 16));
    }
    p[1] = near;
  }};
  if(a[1] < near) {
    clip(a, b);
  } else if(b[1] < near) {
    clip(b, a);
  }
  auto p = project_point(a, view, projection_source::model),
       q = project_point(b, view, projection_source::model);
  auto dx = wrap_long(int64_t(q[1]) - p[1]);
  auto dy = wrap_long(int64_t(p[0]) - q[0]);
  auto magnitude = fast_distance_2d(dx, dy);
  if(!magnitude) {
    return {};
  }
  dx = wrap_long(int64_t(dx) * 2048) / magnitude;
  dy = wrap_long(int64_t(dy) * 2048) / magnitude;
  auto offset{[&](vec3<int32_t> const &v){
    auto shift = view.perspective_shift ? view.perspective_shift : 8;
    auto depth = view.perspective_shift ? v[1] : view.orthographic_divisor;
    auto radius = std::max(2, wrap_long(int64_t(width) * (int64_t(1) << (shift & 31))) / depth);
    return vec2<int32_t>{wrap_long(int64_t(dx) * radius + 1024) >> 11,
                         wrap_long(int64_t(dy) * radius + 1024) >> 11};
  }};
  auto s = offset(a);
  auto t = offset(b);
  std::array<vec2<int32_t>, 4> points{{{p[0] - s[0], p[1] - s[1]},
                                       {p[0] + s[0], p[1] + s[1]},
                                       {q[0] + t[0], q[1] + t[1]},
                                       {q[0] - t[0], q[1] - t[1]}}};
  std::array<vec2<int32_t>, 4> uv{{{frame.left, frame.top},
                                   {frame.left, frame.bottom},
                                   {frame.right, frame.bottom},
                                   {frame.right, frame.top}}};
  std::vector<texture_vertex> result;
  for(size_t i{0}; i < 4; ++i) {
    result.push_back({points[i][0], points[i][1], 0, uv[i][0] * 256, uv[i][1] * 256, 0, 0});
  }
  return result;
}
void draw_beam(framebuffer &target, beam_tracer const &b, beam_type const &type, model_view const &view,
               texture_atlas const &atlas, std::span<texture_descriptor const> frames,
               texture_workspace &workspace) {
  if(b.points.size() < 2) {
    return;
  }
  std::vector<vec3<int32_t>> points;
  for(auto const &p : b.points) {
    points.push_back(transform_point(p, view.camera));
  }
  if(b.jagged) {
    for(int i{0}; i < b.quads; ++i) {
      std::array<camera_vertex, 4> quad{{{points.at(2 * i + 1), {}, 0},
                                         {points.at(2 * i), {}, 0},
                                         {points.at(2 * i + 2), {}, 0},
                                         {points.at(2 * i + 3), {}, 0}}};
      auto projected = project_polygon(quad, view.projection, projection_source::model);
      std::vector<vec2<int32_t>> screen;
      for(auto const &v : projected) {
        screen.push_back(v.position);
      }
      if(screen.size() > 2) {
        draw_solid_polygon(target, screen, view.bounds, uint8_t(type.colour));
      }
    }
  }
  // Retail falls through after each ELF quad and redraws this opaque muzzle stub.
  // One draw has the same pixels and avoids repeating the identical fill.
  auto const &frame{frames[type.frame]};
  auto ribbon = beam_ribbon(points[0], points[1], type.half_width, view.projection, frame);
  if(!ribbon.empty()) {
    draw_linear_texture(target, ribbon, atlas.page(frame.page), {}, view.bounds, {.mode = 0}, workspace);
  }
}
} // namespace earthsiege2

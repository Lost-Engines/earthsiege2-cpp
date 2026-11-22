#include "hud_target.h"
#include <algorithm>
#include "render/polygon_raster.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto target_indicator(hud_target_input const &c, std::span<bitmap const> sprites, uint8_t unlocked,
                      uint8_t locked)->std::vector<hud_target_draw> {
  std::vector<hud_target_draw> commands;
  auto blit{[&](int sprite, int x, int y, int flags, bool canvas){
    commands.push_back({sprite, flags, 0, canvas, {{x, y}}});
  }};
  auto centred{[&](int sprite, vec2<int32_t> p, bool canvas){
    auto const &b{sprites[sprite]};
    blit(sprite, p[0] - int(b.width) / 2, p[1] - int(b.height) / 2, 0, canvas);
  }};
  auto v = c.view_point;
  bool front = v[1] >= c.projection.near_distance;
  if(!v[1]) {
    v[1] = 1;
  }
  auto p = c.selected ? project_point(v, c.projection, projection_source::model) : c.reticle;
  int tolerance = 5 << c.coordinate_shift;
  bool aligned = std::abs(int64_t(p[0]) - c.reticle[0]) <= tolerance &&
                 std::abs(int64_t(p[1]) - c.reticle[1]) <= tolerance;
  centred(c.selected && front && aligned ? (c.locked ? 1 : 2) : 0, c.reticle, true);
  if(!c.selected || !c.armed) {
    return commands;
  }
  if(front && !aligned) {
    // The original box uses ground distance, independently of the arrow's 3D range.
    int distance = std::max(fast_distance_2d(c.player_delta[0], c.player_delta[1]), 1);
    int half = wrap_long(int64_t(c.radius >> 1) << c.projection.perspective_shift) / distance;
    int top = p[1] - half;
    int bottom = p[1] + half;
    int height = std::abs(bottom - top);
    if(height < 25) {
      int adjust = wrap_word((25 - height) >> 1);
      top -= adjust;
      bottom += adjust;
      height = 25;
    } else if(height > 75) {
      int adjust = wrap_word((height - 75) >> 1);
      top += adjust;
      bottom -= adjust;
      height = 75;
    }
    int left = p[0] - height / 2;
    int right = p[0] + height / 2;
    int first = c.locked ? 7 : 3;
    centred(first, p, false);
    if(!c.component) {
      auto const &corner{sprites[first + 1]};
      int w = corner.width;
      int h = corner.height;
      blit(first + 1, left, top, 0, false);
      blit(first + 1, right - w, top, 2, false);
      blit(first + 1, left, bottom - h, 1, false);
      blit(first + 1, right - w, bottom - h, 3, false);
      blit(first + 3, p[0], bottom, 0, false);
      blit(first + 3, p[0], top - int(sprites[first + 3].height), 0, false);
      blit(first + 2, right, p[1], 0, false);
      blit(first + 2, left - int(sprites[first + 2].width), p[1], 0, false);
    }
  }
  if(front && c.area.contains(p[0], p[1])) {
    return commands;
  }
  int magnitude = fast_distance(c.world_delta);
  if(!front || c.view_point[2] > magnitude || c.view_point[2] < -magnitude) {
    p = project_point({c.view_point[0] > 0 ? 10000 : -10000, 1024, 0}, c.projection,
                      projection_source::model);
    p[1] = c.reticle[1];
  }
  int dx = p[0] - c.reticle[0];
  int dy = p[1] - c.reticle[1];
  if(!dx) {
    dx = 1;
  }
  if(!dy) {
    dy = 1;
  }
  int x = (p[0] < c.reticle[0] ? c.area.left : c.area.right) - c.reticle[0];
  int crossing = wrap_long(int64_t(x) * dy) / dx + c.reticle[1];
  int y;
  if(crossing > c.area.top && crossing < c.area.bottom) {
    y = crossing - c.reticle[1];
  } else {
    y = (crossing < c.reticle[1] ? c.area.top : c.area.bottom) - c.reticle[1];
    x = wrap_long(int64_t(y) * dx) / dy;
  }
  auto rotation = rotation_transform({0, 0, wrap_word(direction_angle(x, y) - 16384)});
  int width = (6 << c.coordinate_shift) >> 1;
  int length = 10 << c.coordinate_shift;
  hud_target_draw arrow{-1, 0, c.locked ? locked : unlocked, true, {}};
  for(auto point :
      {vec3<int32_t>{-width, -length, 0}, vec3<int32_t>{0, 0, 0}, vec3<int32_t>{width, -length, 0}}) {
    auto q = rotate_vector(point, rotation);
    arrow.points.push_back({q[0] + c.reticle[0] + x, q[1] + c.reticle[1] + y});
  }
  commands.push_back(std::move(arrow));
  return commands;
}
void draw_target_indicator(framebuffer &frame, std::span<hud_target_draw const> commands,
                           std::span<bitmap const> sprites, std::span<uint8_t const> mask) {
  for(auto const &command : commands) {
    if(command.sprite < 0) {
      draw_solid_polygon(frame, command.points, frame.clip(), uint8_t(command.colour),
                         polygon_winding::detect);
      continue;
    }
    auto const &b{sprites[command.sprite]};
    for(int y{0}; y < int(b.height); ++y) {
      for(int x{0}; x < int(b.width); ++x) {
        int px = command.points[0][0] + x;
        int py = command.points[0][1] + y;
        if(!frame.clip().contains(px, py) || px < 0 || py < 0 || px >= frame.width() || py >= frame.height()) {
          continue;
        }
        if(!command.canvas && !mask[size_t(py) * frame.width() + px]) {
          continue;
        }
        int sy = command.flags & 1 ? int(b.height) - 1 - y : y;
        int sx = command.flags & 2 ? int(b.width) - 1 - x : x;
        if(auto colour = b.pixels[size_t(sy) * b.width + sx]) {
          frame.pixel(px, py, colour);
        }
      }
    }
  }
}
} // namespace earthsiege2

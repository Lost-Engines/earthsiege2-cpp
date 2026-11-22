#include "mission_map.h"
#include <algorithm>
#include "chrome.h"
#include "render/bitmap_raster.h"
#include "render/gouraud_raster.h"
#include "render/line_raster.h"
#include "resources/structures.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
namespace {
rectangle constexpr viewport{291, 67, 585, 292};
void stretch(framebuffer &frame, bitmap const &image, int x, int y, int width, int height) {
  if(width <= 0 || height <= 0) {
    return;
  }
  std::array<vec2<int32_t>, 4> points{{{x, y}, {x + width, y}, {x + width, y + height}, {x, y + height}}};
  std::array<vec2<int32_t>, 4> uv{{{0, 0},
                                   {int(image.width) - 1, 0},
                                   {int(image.width) - 1, int(image.height) - 1},
                                   {0, int(image.height) - 1}}};
  draw_bitmap_polygon(frame, points, uv, image, frame.clip());
}
} // anonymous namespace
shell_mission_map::shell_mission_map(resource_store const &resources, mission_script const &script,
                                     int members)
    : icons{read_bitmaps(resources.read("dba/mis_icon.dba", program::shell))},
      squad_count{members} {
  for(size_t i{0}; i < script.table(mission_block::points).size(); ++i) {
    auto p = script.point(i);
    points.push_back({p[0], p[1]});
  }
  if(points.empty()) {
    throw std::runtime_error{"mission map has no coordinates"};
  }
  bounds = {points[0][0], points[0][1], points[0][0], points[0][1]};
  for(auto const &p : points) {
    bounds.left = std::min(bounds.left, p[0]);
    bounds.right = std::max(bounds.right, p[0]);
    bounds.top = std::min(bounds.top, p[1]);
    bounds.bottom = std::max(bounds.bottom, p[1]);
  }
  bounds.left -= 10000;
  bounds.right += 10000;
  bounds.top -= 10000;
  bounds.bottom += 10000;
  int half_x = (bounds.right - bounds.left) >> 1;
  int half_y = (bounds.bottom - bounds.top) >> 1;
  altitude_limit = std::max(half_x * 128 / 147, half_y * 128 / 112);
  camera = {bounds.left + half_x, bounds.top + half_y, std::max(1, altitude_limit)};
  auto point{[&](int index){
    return index >= 0 && size_t(index) < points.size() ? points[index] : vec2<int32_t>{};
  }};
  auto const &groups{script.table(mission_block::groups)};
  auto const &orders{script.table(mission_block::orders)};
  auto const &routes{script.table(mission_block::routes)};
  auto const &g{groups.at(0)};
  mission_record const *order = g[45] >= 0 ? &orders.at(g[45]) : nullptr;
  if(order && order->at(3) >= 0) {
    route = routes.at(order->at(3));
  }
  for(auto const &b : script.table(mission_block::bases)) {
    bases.push_back({b[0], b[1], b[13]});
  }
  for(auto const &owner : groups) {
    if(owner[20] == 2) {
      for(int i{0}; i < 20; ++i) {
        int member = owner[25 + i];
        if(member < 0 || size_t(member) >= bases.size()) {
          continue;
        }
        auto &b{bases[member]};
        b.shown = owner[77];
        if(owner[22] >= 0) {
          b.point = owner[22];
        } else if(owner[24] >= 0 && !routes.at(owner[24]).empty()) {
          b.point = routes.at(owner[24]).front();
        }
      }
    }
  }
  int heading{0};
  if(g[23] >= 0) {
    heading = script.table(mission_block::headings).at(g[23]).at(0);
  } else if(route.size() > 1) {
    auto a = point(route[0]);
    auto b = point(route[1]);
    heading = wrap_word(direction_angle(b[0] - a[0], b[1] - a[1]) - 16384);
  }
  auto anchor = point(g[22]);
  if(g[22] < 0 && !route.empty()) {
    anchor = point(route[0]);
  } else if(g[22] < 0 && order) {
    anchor = point(order->at(2));
  }
  auto forms = read_mobile_formations(resources.read("dat/mforms.dat"), false);
  int form = order ? order->at(1) : -1;
  int cosine = model_cosine(heading);
  int sine = model_cosine(heading - 16384);
  for(int i{0}; i < 20; ++i) {
    squad_refs[i] = g[25 + i];
    if(squad_refs[i] < 0 || size_t(squad_refs[i]) >= script.table(mission_block::hercs).size()) {
      continue;
    }
    squad[i] = anchor;
    if(i && form >= 0 && size_t(form) < forms.size() && size_t(i - 1) < forms[form].size()) {
      auto const &v{forms[form][i - 1]};
      squad[i][0] += wrap_word((v[0] * cosine - v[1] * sine + 8192) >> 14);
      squad[i][1] += wrap_word((v[0] * sine + v[1] * cosine + 8192) >> 14);
    }
  }
  // The settled introduction ends on the squad view, clamped to the mission bounds.
  rectangle squad_bounds{squad[0][0], squad[0][1], squad[0][0], squad[0][1]};
  for(int i{0}; i < std::min(members, 20); ++i) {
    if(squad_refs[i] >= 0) {
      squad_bounds.left = std::min(squad_bounds.left, squad[i][0]);
      squad_bounds.right = std::max(squad_bounds.right, squad[i][0]);
      squad_bounds.top = std::min(squad_bounds.top, squad[i][1]);
      squad_bounds.bottom = std::max(squad_bounds.bottom, squad[i][1]);
    }
  }
  half_x = ((squad_bounds.right - squad_bounds.left) >> 1) + 250000;
  half_y = ((squad_bounds.bottom - squad_bounds.top) >> 1) + 250000;
  camera = clamp({squad_bounds.left + half_x - 250000, squad_bounds.top + half_y - 250000,
                  std::max(half_x * 128 / 147, half_y * 128 / 112)});
  auto stem = "zone" + std::to_string(script.header[1]);
  auto data = resources.read("dat/" + stem + ".dat");
  binary_reader header{data};
  header.take(8);
  int shift = header.integer<int32_t>();
  auto height = read_bitmaps(resources.read("dba/" + stem + ".dba")).at(0);
  int x0 = (bounds.left - 100000) >> shift, y0 = (bounds.top - 100000) >> shift,
      x1 = (bounds.right + 100000) >> shift, y1 = (bounds.bottom + 100000) >> shift;
  int columns = x1 - x0 + 1;
  int rows = y1 - y0 + 1;
  int pixel = std::min(640 / columns, 400 / rows);
  if(pixel <= 0) {
    throw std::runtime_error{"mission relief exceeds native canvas"};
  }
  framebuffer canvas{columns * pixel, rows * pixel};
  auto colour{[&](int x, int y)->uint8_t {
    // The original reads the adjacent heap at the last northern row. Keep the
    // missing sample at zero rather than depending on allocation contents.
    int row = int(height.height) - 1 - y;
    int64_t index = int64_t(row) * height.width + x;
    auto value =
        x >= 0 && y >= 0 && row >= 0 && index < int64_t(height.pixels.size()) ? height.pixels[index] : 0;
    return std::min(int(value), 127) / 5 + 209;
  }};
  for(int y = y1, top{0}; y > y0; --y, top += pixel) {
    for(int x = x0, left{0}; x < x1; ++x, left += pixel) {
      uint8_t a{0};
      uint8_t b{0};
      uint8_t c{0};
      uint8_t d{0};
      if(y >= 0 && y < int(height.height) && x >= 0 && x < int(height.width)) {
        a = colour(x, y);
        b = colour(x, y + 1);
        c = colour(x + 1, y + 1);
        d = colour(x + 1, y);
      }
      draw_gouraud_triangle(canvas, {{{left, top + pixel}, {left, top}, {left + pixel, top}}}, {a, b, c},
                            canvas.clip());
      draw_gouraud_triangle(canvas, {{{left, top + pixel}, {left + pixel, top}, {left + pixel, top + pixel}}},
                            {a, c, d}, canvas.clip());
    }
  }
  relief = {static_cast<unsigned>(canvas.width()),
            static_cast<unsigned>(canvas.height()),
            0,
            {canvas.pixels().begin(), canvas.pixels().end()}};
}
auto shell_mission_map::clamp(vec3<int32_t> v) const->vec3<int32_t> {
  v[2] = std::min(v[2], altitude_limit);
  int x = 147 * v[2] >> 7;
  int y = 113 * v[2] >> 7;
  v[0] = std::min(std::max(v[0], x + bounds.left - 100000), bounds.right + 100000 - x);
  v[1] = std::min(std::max(v[1], y + bounds.top - 100000), bounds.bottom + 100000 - y);
  return v;
}
auto shell_mission_map::project(vec2<int32_t> const &p) const->vec2<int32_t> {
  return {438 + wrap_long(int64_t(p[0] - camera[0]) * 128) / camera[2],
          180 - wrap_long(int64_t(p[1] - camera[1]) * 128) / camera[2]};
}
void shell_mission_map::move(int direction) {
  auto next = camera;
  if(direction < 4) {
    if(direction < 2) {
      next[1] += (direction ? -pan_step : pan_step);
    } else {
      next[0] += (direction == 2 ? -pan_step : pan_step);
    }
    if(clamp(next) == next) {
      camera = next;
    }
  } else if(direction == 4 && camera[2] - 50000 >= 50000) {
    camera[2] -= 50000;
    pan_step = wrap_long(int64_t((camera[2] - 50000) >> 3) * (95000 >> 3)) / (950000 >> 3) * 8 + 5000;
  } else if(direction == 5) {
    next[2] += 50000;
    if(clamp(next) == next) {
      camera = next;
      pan_step =
          altitude_limit == 50000
              ? 5000
              : wrap_long(int64_t((camera[2] - 50000) >> 8) * 95000) / (altitude_limit - 50000) * 256 + 5000;
    }
  }
  camera = clamp(camera);
}
void shell_mission_map::icon(framebuffer &target, vec2<int32_t> point, int index, uint8_t colour,
                             int world_size, int drawn_size, int threshold) const {
  auto p = project(point);
  int size = world_size * 128 / camera[2];
  auto const &image{icons.at(index)};
  if(size < threshold) {
    target.pixel(p[0], p[1], colour);
  } else if(size < int(image.height)) {
    stretch(target, image, p[0] - (size >> 1), p[1] - (size >> 1), size, size);
  } else {
    target.image(image, p[0] - (drawn_size >> 1), p[1] - (drawn_size >> 1), true);
  }
}
void shell_mission_map::draw(framebuffer &target) const {
  clip_scope scope{target, viewport};
  target.fill(viewport, 16);
  auto a = project({bounds.left - 100000, bounds.bottom + 100000}),
       b = project({bounds.right + 100000, bounds.top - 100000});
  stretch(target, relief, a[0], a[1], b[0] - a[0], b[1] - a[1]);
  auto origin = project({0, 0});
  int spacing = std::abs(project({3200000, 3200000})[0] - origin[0]);
  auto line{[&](vec2<int32_t> first, vec2<int32_t> last, uint8_t c){
    draw_line(target, first, last, target.clip(), c);
  }};
  if(spacing > 0) {
    for(int i{0}, x = origin[0]; x != 585 && x <= 585; x = origin[0] + (++i * spacing >> 4)) {
      line({x, 67}, {x, 293}, 15);
    }
    for(int i{-1}, x = origin[0] - (spacing >> 4); x > 291; x = origin[0] + (--i * spacing >> 4)) {
      line({x, 67}, {x, 293}, 15);
    }
    for(int i{0}, y = origin[1]; y != 293 && y <= 293; y = origin[1] + (++i * spacing >> 4)) {
      line({291, y}, {585, y}, 15);
    }
    for(int i{-1}, y = origin[1] - (spacing >> 4); y > 67; y = origin[1] + (--i * spacing >> 4)) {
      line({291, y}, {585, y}, 15);
    }
  }
  a = project({bounds.left, bounds.top});
  b = project({bounds.right, bounds.bottom});
  line(a, {b[0], a[1]}, 10);
  line({a[0], b[1]}, a, 10);
  line(b, {a[0], b[1]}, 10);
  line({b[0], a[1]}, b, 10);
  for(size_t i{1}; i < route.size(); ++i) {
    line(project(points.at(route[i - 1])), project(points.at(route[i])), 14);
  }
  for(auto const &s : bases) {
    bool hostile = !(s.type < 24 || (s.type >= 45 && s.type <= 54));
    if(!(hostile ? s.shown == 1 : s.shown != 0) || s.point < 0) {
      continue;
    }
    int frame = hostile ? 8 : 10;
    int drawn{16};
    int threshold{8};
    if((s.type >= 4 && s.type <= 6) || (s.type >= 8 && s.type <= 11) || s.type == 13 || s.type == 14 ||
       s.type == 16 || (s.type >= 18 && s.type <= 20)) {
      frame = 11;
      drawn = 10;
      threshold = 5;
    }
    if(s.type == 26 || (s.type >= 28 && s.type <= 30) || (s.type >= 32 && s.type <= 35) || s.type == 37 ||
       s.type == 39 || s.type == 40) {
      frame = 9;
      drawn = 10;
      threshold = 5;
    }
    if(s.type >= 45 && s.type <= 64) {
      frame = s.type <= 54 ? 24 : 25;
      drawn = 5;
      threshold = 3;
    }
    icon(target, points.at(s.point), frame, hostile ? 33 : 10, 50000, drawn, threshold);
  }
  for(size_t i{1}; i < route.size() && i <= 9; ++i) {
    auto p = project(points.at(route[i]));
    target.image(icons.at(13 + i), p[0] - 6, p[1] - 6, true);
  }
  for(int i{0}, shown{0}; i < 20 && shown < squad_count; ++i) {
    if(squad_refs[i] >= 0) {
      icon(target, squad[i], squad_refs[i] ? 5 : 3, 33, 100000, 10, 5);
      ++shown;
    }
  }
}
} // namespace earthsiege2

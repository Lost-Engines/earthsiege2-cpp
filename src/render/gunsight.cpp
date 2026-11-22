#include "gunsight.h"
#include "render/polygon_raster.h"
#include "simulation/fixed_math.h"
#include "simulation/navigation.h"
namespace earthsiege2 {
void hud_clock::tick(uint32_t now) {
  if(now > deadline) {
    deadline = now + 60;
    seconds = (seconds + 1) % 6000;
  }
}
auto hud_clock::text() const->std::string {
  return {char('0' + seconds / 600), char('0' + (seconds / 60) % 10), ':', char('0' + (seconds % 60) / 10),
          char('0' + seconds % 10)};
}
auto display_speed(bool flyer, int32_t speed, int16_t displayed, int32_t maximum)->int32_t {
  if(maximum <= 0) {
    throw std::runtime_error{"invalid display speed denominator"};
  }
  if(flyer) {
    return wrap_long((int64_t(speed) * displayed + (displayed < 0 ? 1 - maximum : maximum - 1)) / maximum);
  }
  return wrap_long(int64_t(wrap_word(speed)) * displayed) / maximum;
}
auto make_waypoint_indicator(vec3<int32_t> const &position, vec3<int32_t> const &point, int16_t heading,
                             rectangle r, int shift, bool marker, int cursor)->waypoint_indicator {
  int s = 1 << shift;
  uint16_t error = uint16_t(heading - point_bearing(point, position));
  int y = r.top - 4 * s;
  waypoint_indicator result;
  result.colour = marker ? 13 : 14;
  int range = fast_distance_2d(wrap_long(int64_t(point[0]) - position[0]),
                               wrap_long(int64_t(point[1]) - position[1]));
  result.metres = range / 1000 * 6;
  if(error > 0xe38 && error < 0x8000) {
    int x = r.right + 2 * s;
    result.points = {{x + 4 * s, y}, {x, y + (5 * s) / 2}, {x, y - (5 * s) / 2}};
  } else if(error >= 0x8000 && error < 0xf1c8) {
    int x = r.left - 2 * s;
    result.points = {{x - 4 * s, y}, {x, y - (5 * s) / 2}, {x, y + (5 * s) / 2}};
  } else {
    int x = r.left + ((r.right - r.left) >> 1) + int(wrap_word(error)) * (r.right - r.left) / 0x1c70;
    result.points = {{x, y + (5 * s) / 2}, {x - (5 * s) / 2, y}, {x, y - (5 * s) / 2}, {x + (5 * s) / 2, y}};
  }
  if(!marker) {
    result.caption = "WAYPOINT " + std::to_string(cursor + 1) + ": " + std::to_string(result.metres) + " M.";
  }
  return result;
}
void nav_marker::drop(vec3<int32_t> const &point) {
  position = point;
  present = true;
  armed = false;
}
auto nav_marker::tick(vec3<int32_t> const &player)->bool {
  if(!present) {
    return false;
  }
  int range = fast_distance_2d(wrap_long(int64_t(player[0]) - position[0]),
                               wrap_long(int64_t(player[1]) - position[1]));
  if(armed && range < 10000) {
    present = false;
    return true;
  }
  if(!armed && range > 10000) {
    armed = true;
  }
  return false;
}
gunsight_renderer::gunsight_renderer(resource_store const &r)
    : hud{read_bitmaps(r.read("hba/hud.hba"))},
      captions{read_font(r.read("hfn/hud2.hfn"))},
      values{read_font(r.read("hfn/hud3.hfn"))},
      dark{read_font(r.read("hfn/dark.hfn"))},
      strings{read_string_groups(r.read("str/strings0.str"))} {}
void gunsight_renderer::draw(framebuffer &frame, cockpit_layout const &layout, gunsight_values const &s) {
  clock.tick(s.coarse_time);
  auto speed = layout.point(1128);
  auto time = layout.point(1120);
  // Labels use the original device-coordinate ink baseline, not font cell height.
  int baseline = speed[1] + values.ink_height;
  frame.text(captions, "SPEED:", speed[0], baseline);
  frame.text(values, std::to_string(s.speed) + " K/H", speed[0] + captions.text_width("SPEED:") + 4,
             baseline);
  int left = time[0] - values.text_width("00000");
  frame.text(values, clock.text(), left, time[1] + values.ink_height);
  frame.text(captions, "TIME:", left - 4 - captions.text_width("TIME:"), time[1] + captions.ink_height);
  auto tape = layout.rect(1104);
  auto draw_waypoint{[&](vec3<int32_t> const &point, bool is_marker){
    auto w = make_waypoint_indicator(s.position, point, s.heading, tape, 1, is_marker, s.route_cursor);
    draw_solid_polygon(frame, w.points, frame.clip(), w.colour, polygon_winding::preserve);
    if(!is_marker) {
      w.caption = strings.at(37).at(1).text + std::to_string(s.route_cursor + 1) + ": " +
                  std::to_string(w.metres) + " M.";
      auto r = tape;
      r.top += 6;
      r.bottom += 6;
      cockpit_label(frame, values, w.caption, r);
    }
  }};
  if(marker.present) {
    draw_waypoint(marker.position, true);
  }
  if(s.waypoint) {
    draw_waypoint(*s.waypoint, false);
  }
  if(s.track) {
    auto r = layout.rect(1164);
    frame.image(hud.at(14), r.left, r.top, true);
    cockpit_label(frame, dark, strings.at(37).at(0).text, r);
  }
}
void gunsight_renderer::altitude(framebuffer &frame, cockpit_layout const &layout, int32_t height,
                                  int32_t ground, int32_t highest) const {
  // Gunsight_PaintAltitudeScale (v1.0 0x43dd70). Binary zones have height base 0.
  auto anchor = layout.point(1136);
  anchor[0] += 140;
  anchor[1] -= 36;
  auto const &upper{hud.at(15)};
  auto const &lower{hud.at(16)};
  auto const &marker{hud.at(17)};
  int top = anchor[1] + int(upper.height);
  int foot = anchor[1] + 72 - int(lower.height);
  auto row{[&](int32_t value){
    return std::clamp(foot - wrap_long(int64_t(value) * (foot - top)) / (highest + 5000), top, foot);
  }};
  frame.image(upper, anchor[0], anchor[1], true);
  frame.image(lower, anchor[0], foot, true);
  int right = anchor[0] + int(upper.width);
  int left = right - 2;
  int terrain_row = row(ground);
  frame.fill({left, top, left, terrain_row}, 0x49);
  frame.fill({right, top, right, terrain_row}, 0x49);
  frame.fill({left, terrain_row, right, foot}, 0x4b);
  frame.image(marker, (right - left) / 2 + left - int(marker.width) / 2 + 1,
              row(height) - int(marker.height) / 2, true);
  // Retail's frame-18 tape is wholly clipped after a context translation error.
}
} // namespace earthsiege2

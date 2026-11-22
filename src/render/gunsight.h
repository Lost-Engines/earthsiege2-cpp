#pragma once
#include "render/cockpit_instruments.h"
#include "render/hud_target.h"
namespace earthsiege2 {
struct hud_clock {
  uint32_t deadline{0};
  int seconds{5999};
  void tick(uint32_t coarse_time);
  auto text() const->std::string;
};
auto display_speed(bool flyer, int32_t speed, int16_t displayed_maximum, int32_t maximum)->int32_t;
struct waypoint_indicator {
  std::vector<vec2<int32_t>> points;
  uint8_t colour{0};
  int metres{0};
  std::string caption;
};
auto make_waypoint_indicator(vec3<int32_t> const &position, vec3<int32_t> const &point, int16_t heading,
                             rectangle rect, int shift, bool marker, int cursor)->waypoint_indicator;
struct nav_marker {
  vec3<int32_t> position{};
  bool present{false};
  bool armed{false};
  void drop(vec3<int32_t> const &point);
  auto tick(vec3<int32_t> const &player)->bool;
};
struct gunsight_values {
  vec3<int32_t> position{};
  std::optional<vec3<int32_t>> waypoint;
  int16_t heading{0};
  int speed{0};
  int route_cursor{0};
  bool track{false};
  uint32_t coarse_time{0};
};
class gunsight_renderer {
  std::vector<bitmap> hud;
  font captions;
  font values;
  font dark;
  std::vector<std::vector<attributed_string>> strings;

public:
  hud_clock clock;
  nav_marker marker;
  explicit gunsight_renderer(resource_store const &resources);
  void draw(framebuffer &frame, cockpit_layout const &layout, gunsight_values const &state);
  void altitude(framebuffer &frame, cockpit_layout const &layout, int32_t height,
                int32_t ground, int32_t highest) const;
};
} // namespace earthsiege2

#pragma once
#include "render/hud_target.h"
#include "render/projection.h"
#include "resources/cockpit.h"
namespace earthsiege2 {
auto draw_energy_meter(framebuffer &frame, rectangle rect, int value, int range = 1024, bool repaint = false)
    -> int;
auto throttle_bottom(rectangle track, int knob_height, int value) -> int;
auto shield_colours(int front, int rear) -> std::array<std::array<uint8_t, 3>, 6>;
struct heading_slice {
  int first, second, x;
};
auto heading_position(int16_t heading, int width, int left) -> heading_slice;
struct cockpit_values {
  int energy{}, front{}, rear{}, throttle{};
  int16_t heading{}, twist{};
};
class cockpit_renderer {
  cockpit_layout layout_;
  bitmap front, heads_down;
  std::vector<uint8_t> mask;
  std::vector<bitmap> throttle, heading, hud;
  palette schemes;
  int scheme;

public:
  cockpit_renderer(resource_store const &resources, int scheme);
  auto layout() const -> cockpit_layout const & {
    return layout_;
  }
  auto projection() const -> camera_projection;
  auto viewport() const -> rectangle;
  void target(framebuffer &frame, hud_target_input input) const;
  auto draw(framebuffer &frame, palette const &world, cockpit_values const &values) const -> palette;
};
} // namespace earthsiege2

#pragma once
#include "render/hud_target.h"
#include "render/projection.h"
#include "resources/cockpit.h"
namespace earthsiege2 {
auto draw_energy_meter(framebuffer &frame, rectangle rect, int value, int range = 1024, bool repaint = false,
                       std::array<uint8_t, 3> colours = {16, 98, 97})->int;
auto throttle_bottom(rectangle track, int knob_height, int value)->int;
auto shield_colours(int front, int rear)->std::array<std::array<uint8_t, 3>, 6>;
struct heading_slice {
  int first;
  int second;
  int x;
};
auto heading_position(int16_t heading, int width, int left)->heading_slice;
struct cockpit_values {
  int energy{0};
  int front{0};
  int rear{0};
  int throttle{0};
  int16_t heading{0};
  int16_t twist{0};
  bool hud_dark{false};
};
class cockpit_renderer {
  cockpit_layout layout_;
  std::array<bitmap, 3> canopies;
  std::array<raster_regions, 4> regions_;
  std::vector<bitmap> throttle;
  std::vector<bitmap> heading;
  std::vector<bitmap> hud;
  palette schemes;
  int scheme;

public:
  cockpit_renderer(resource_store const &resources, int scheme);
  auto layout() const->cockpit_layout const& {
    return layout_;
  }
  auto regions(int view = 0) const->raster_regions const& {
    return regions_.at(view);
  }
  auto projection(int view = 0) const->camera_projection;
  auto viewport(int view = 0) const->rectangle;
  void target(framebuffer &frame, hud_target_input input, int view = 0, int projection_y = 0) const;
  void backdrop(framebuffer &frame, int view = 0) const;
  void paint(framebuffer &frame, cockpit_values const &values, int view = 0) const;
  void scroll(framebuffer &frame, int offset, int view = 0) const;
  auto draw(framebuffer &frame, palette const &world, cockpit_values const &values, int view = 0) const
->palette;
};
// Each original palette retains its own shield-ring colours across flashes.
class cockpit_palette {
  std::array<palette, 2> palettes;
  std::array<int, 2> last_shields{};
  int last_balance{512};
  unsigned dirty{0};

public:
  cockpit_palette(resource_store const &resources, int world, int scheme);
  void update(bool impact, std::array<int, 2> shields, int balance, bool repaint, bool filling = false);
  auto colours(bool impact) const->palette const& {
    return palettes[impact];
  }
};
} // namespace earthsiege2

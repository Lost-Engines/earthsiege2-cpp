#pragma once
#include "render/cockpit_renderer.h"
#include "render/panel_lifecycle.h"
#include "resources/strings.h"
#include "simulation/mission_combat.h"
namespace earthsiege2 {
auto weapon_display_name(weapon_state const &weapon, combat_catalog const &catalog) -> std::string;
struct scanner_contact {
  int id{}, x{}, y{}, colour{};
};
struct scanner_state {
  int range_index{2}, target{-1}, metres{};
  bool passive{true};
  std::vector<scanner_contact> contacts;
};
auto scanner_range(int index) -> int;
void update_scanner(scanner_state &state, sensor_unit const &viewer, std::span<sensor_unit const> units);
// Original device-coordinate label placement, including the two-pixel final advance trim.
void cockpit_label(framebuffer &frame, font const &face, std::string_view text, rectangle rect,
                   int align = 2);
// State retained by each native gauge between the mount's exchange and
// the next CockpitView_PerFrameUpdate paint.
struct weapon_gauge_picture {
  bool selected{}, ready{}, grouped{}, destroyed{}, toggled{};
  int count{}, charge{};
};
auto weapon_gauge_pictures(herc_combat const &herc, int range)
    -> std::array<weapon_gauge_picture, 10>;
class cockpit_instruments {
  std::vector<bitmap> weapons, underlay, mfd, radar, mfd_damage;
  font white, grey, green, dark;
  std::vector<std::vector<attributed_string>> strings;
  std::array<uint8_t, 27> logical{};
  auto caption(size_t group, size_t entry) const -> std::string const &;

public:
  scanner_state scanner;
  explicit cockpit_instruments(resource_store const &resources);
  void console(framebuffer &frame, cockpit_layout const &layout, herc_combat const &herc,
               combat_catalog const &catalog, int target_range = 0, bool track_hidden = false,
               std::span<weapon_panel_picture const> panels = {},
               std::span<weapon_gauge_picture const> gauges = {}) const;
  void draw_scanner(framebuffer &frame, cockpit_layout const &layout, int16_t twist, int pressed = -1,
                    int startup_frame = -1) const;
  void draw_mfd_chrome(framebuffer &frame, cockpit_layout const &layout, int mode, int pressed = -1) const;
  void draw_mfd_interruption(framebuffer &frame, cockpit_layout const &layout, int scanner, int wipe) const;
  auto mfd_button(cockpit_layout const &layout, int x, int y, int mode) const -> int;
  // Scanner-specific button hit. Returns the original MFD button index, or -1.
  auto scanner_button(cockpit_layout const &layout, int x, int y) const -> int;
};
} // namespace earthsiege2

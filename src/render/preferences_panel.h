#pragma once
#include "render/framebuffer.h"
#include "resources/resource_store.h"
#include "resources/strings.h"
#include "simulation/preferences.h"
namespace earthsiege2 {
class preferences_art {
  std::vector<bitmap> plates;
  std::vector<bitmap> controls;
  font title;
  font body;
  std::array<font, 4> faces;
  std::vector<std::vector<attributed_string>> texts;
  std::vector<std::vector<attributed_string>> control_texts;
  uint8_t background;
  void label(framebuffer &frame, font const &face, std::string_view text, rectangle rect, bool centred = true,
             bool fill = false, int margin = 0) const;

public:
  explicit preferences_art(resource_store const &resources);
  static auto preference_button(int row)->rectangle;
  static auto control_button(int row)->rectangle;
  static auto hit(int x, int y, bool controls)->int;
  void paint(framebuffer &frame, game_options const &values, preference_panel_state const &state,
             int pressed = -1) const;
  void paint(framebuffer &frame, game_options const &values, controls_panel_state const &state,
             int pressed = -1) const;
};
} // namespace earthsiege2

#pragma once
#include "render/framebuffer.h"
#include "resources/mission.h"
#include "resources/resource_store.h"
#include "resources/strings.h"
#include "simulation/alert_panel.h"
#include <optional>
namespace earthsiege2 {
// Resolve exactly the text records the native constructors receive.
auto mission_objective_lines(mission_script const &script, std::span<std::string const> text)
    -> std::vector<std::string>;
auto outstanding_objective_lines(mission_script const &script, std::span<std::string const> text, int index)
    -> std::optional<std::vector<std::string>>;
class alert_art {
  std::vector<bitmap> plates, buttons, objectives;
  font title, body, yellow;
  std::array<font, 2> faces;
  std::vector<std::vector<attributed_string>> strings, objective_strings;

public:
  explicit alert_art(resource_store const &resources);
  static auto bounds(int status) -> rectangle;
  static auto button(alert_panel_state const &state, int row) -> rectangle;
  static auto hit(alert_panel_state const &state, int x, int y) -> int;
  void paint(framebuffer &frame, alert_panel_state const &state,
             std::optional<std::vector<std::string>> const &text = {}, int pressed = -1) const;
};
} // namespace earthsiege2

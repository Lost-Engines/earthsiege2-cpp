#pragma once
#include "render/framebuffer.h"
#include "resources/cockpit.h"
#include "resources/strings.h"
#include "simulation/message_port.h"
#include "simulation/mission_combat.h"
#include <map>
namespace earthsiege2 {
auto computer_message_plan(computer_messages const &computer, rectangle rect, font const &face,
                           std::span<uint8_t const, 27> colours, uint32_t now, bool transition = false)
    -> std::vector<std::vector<int32_t>>;
class cockpit_messages {
  std::map<int, attributed_string> catalog;
  font red;
  std::array<uint8_t, 27> colours;

public:
  computer_messages computer;
  explicit cockpit_messages(resource_store const &resources);
  void post(int id, uint32_t now);
  void replace(int first, int second, int selected, uint32_t now);
  void handle(combat_event const &event, uint32_t now);
  void draw(framebuffer &frame, cockpit_layout const &layout, uint32_t now, bool transition = false) const;
};
} // namespace earthsiege2

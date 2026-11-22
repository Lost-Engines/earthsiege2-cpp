#pragma once
#include <map>
#include "campaign/economy.h"
#include "shell/chrome.h"
namespace earthsiege2 {
struct shell_part {
  int16_t id{0};
  int16_t frame{0};
  int16_t flags{0};
  int32_t x{0};
  int32_t y{0};
  int32_t outline_x{0};
  int32_t outline_y{0};
};
struct shell_layout {
  std::vector<shell_part> body;
  std::optional<shell_part> internals;
  std::map<int16_t, std::vector<shell_part>> weapons;
  auto socket(int weapon, int part) const->shell_part const *;
};
struct weapon_picture {
  int16_t id{0};
  int16_t frame{0};
  int32_t x{0};
  int32_t y{0};
};
auto condition_level(int value)->int;
auto condition_colour(int value)->uint8_t;
class hangar_art {
  resource_store const &resources;
  std::map<std::string, std::vector<bitmap>> banks;
  auto bank(std::string const &name)->std::vector<bitmap> const &;
  void part(framebuffer &frame, rectangle box, shell_part const &part, std::string const &bank,
            std::span<std::pair<uint8_t, uint8_t> const> remaps = {});

public:
  std::array<shell_layout, 9> arming;
  std::array<shell_layout, 9> repair;
  std::array<std::vector<rectangle>, 9> arm_hotspots;
  std::array<std::vector<rectangle>, 9> repair_hotspots;
  std::vector<weapon_picture> weapons;
  std::vector<weapon_picture> guidance;
  explicit hangar_art(resource_store const &resources);
  void bay(framebuffer &frame, shell_painter &ui, hangar_machine const *machine, int hardpoint = -1);
  auto diagram(framebuffer &frame, shell_painter &ui, hangar_machine const *machine, bool internals)
->std::vector<std::pair<int, rectangle>>;
  void blueprint(framebuffer &frame, shell_painter &ui, rectangle box, int type);
  void weapon(framebuffer &frame, rectangle box, int weapon, int guidance = -1);
};
} // namespace earthsiege2

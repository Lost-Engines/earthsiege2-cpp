#pragma once
#include "render/framebuffer.h"
#include "resources/strings.h"
namespace earthsiege2 {
struct flash_comm {
  int selected{0};
  int row{0};
  std::array<uint8_t, 6> flags{};
  auto verb(int index) const->int;
  void transmitted(bool accepted);
  void step(int direction);
  static auto hit(int x, int y)->int;
  // Native painter operations: fill, row label/font/hotkey, selected-row plate.
  auto paint(std::span<attributed_string const> orders, bool pressed)->std::vector<std::vector<int32_t>>;
};
} // namespace earthsiege2

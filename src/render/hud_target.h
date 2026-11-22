#pragma once
#include "render/framebuffer.h"
#include "render/projection.h"
namespace earthsiege2 {
struct hud_target_input {
  vec3<int32_t> world_delta{};
  vec3<int32_t> view_point{};
  vec2<int32_t> player_delta{};
  camera_projection projection;
  vec2<int32_t> reticle{};
  rectangle area;
  int radius{0};
  int coordinate_shift{1};
  bool selected{false};
  bool armed{false};
  bool locked{false};
  bool component{false};
};
struct hud_target_draw {
  int sprite{-1};
  int flags{0};
  int colour{0};
  bool canvas{true};
  std::vector<vec2<int32_t>> points;
};
auto target_indicator(hud_target_input const &input, std::span<bitmap const> sprites, uint8_t unlocked = 14,
                      uint8_t locked = 10)->std::vector<hud_target_draw>;
void draw_target_indicator(framebuffer &frame, std::span<hud_target_draw const> commands,
                           std::span<bitmap const> sprites, std::span<uint8_t const> canopy_mask);
} // namespace earthsiege2

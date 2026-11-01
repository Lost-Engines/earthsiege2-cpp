#pragma once
#include "render/framebuffer.h"
#include "render/projection.h"
namespace earthsiege2 {
struct hud_target_input {
  vec3<int32_t> world_delta{}, view_point{};
  vec2<int32_t> player_delta{};
  camera_projection projection;
  vec2<int32_t> reticle{};
  rectangle area;
  int radius{}, coordinate_shift{1};
  bool selected{}, armed{}, locked{}, component{};
};
struct hud_target_draw {
  int sprite{-1}, flags{}, colour{};
  bool canvas{true};
  std::vector<vec2<int32_t>> points;
};
auto target_indicator(hud_target_input const &input, std::span<bitmap const> sprites, uint8_t unlocked = 14,
                      uint8_t locked = 10) -> std::vector<hud_target_draw>;
void draw_target_indicator(framebuffer &frame, std::span<hud_target_draw const> commands,
                           std::span<bitmap const> sprites, std::span<uint8_t const> canopy_mask);
} // namespace earthsiege2

#pragma once
#include "render/framebuffer.h"
#include "resources/model.h"
namespace earthsiege2 {
// Original queue ignores a new request while any prior command is pending.
auto queue_cockpit_view(int current, int pending, int command) -> int;
struct heads_down_map_state {
  rectangle bounds{};
  vec2<int32_t> half{}, centre{}, pan{};
  int32_t full{}, scale{}, pan_step{};
  void configure(rectangle mission, vec2<int32_t> half_size);
  void recompute_step();
  void zoom(bool in);
  void move(int axis, int direction);
  void clamp();
  void follow(vec2<int32_t> player);
  auto project(vec2<int32_t> point, vec2<int32_t> origin = {}) const -> vec2<int32_t>;
  auto unproject(vec2<int32_t> point, vec2<int32_t> origin = {}) const -> vec2<int32_t>;
};
struct heads_down_marker {
  int frame{}, kind{}, extent{}, nominal{};
  uint16_t heading{};
  bool destroyed{}, active{};
  int distance{}, scale{};
  vec2<int32_t> point{};
};
struct heads_down_marker_paint {
  int half{};
  std::vector<std::vector<int>> commands;
};
// Commands: sprite (0, frame, x, y), rectangle (1, mode, bounds), ellipse (2, mode, bounds).
auto paint_heads_down_marker(heads_down_marker const &marker, std::span<bitmap const> icons)
    -> heads_down_marker_paint;
} // namespace earthsiege2

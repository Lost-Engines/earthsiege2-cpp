#pragma once
#include "simulation/projectile_motion.h"
namespace earthsiege2 {
struct mfd_mode {
  int selected{3};
  int16_t saved{0};
  int16_t holding{-1};
  bool armed{true};
  auto select(int value)->bool;
  auto synchronize(bool electro_optical)->bool;
};
struct missile_camera_input {
  uint32_t now{0};
  bool tracked{false};
  bool live{false};
  bool strike{false};
  bool ammunition{false};
  bool locked{false};
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
};
enum class missile_picture {
  flash,
  world,
  ready,
  empty
};
struct missile_camera_picture {
  missile_picture kind{};
  int background{0};
  int lock_font{0};
  int lock_background{0};                                                      // Logical colours, not palette indices.
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
};
struct missile_camera_state {
  bool previous_strike{false};
  bool flash_phase{false};
  uint32_t deadline{0};
  uint8_t dirty{0};
  // 0 retains the previous bitmap; 1 paints it; 2 only flushes that bitmap.
  auto update(bool tracked, bool enabled, bool locked)->int;
  auto paint(missile_camera_input &input)->missile_camera_picture;
};
} // namespace earthsiege2

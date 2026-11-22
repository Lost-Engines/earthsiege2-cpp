#pragma once
#include <optional>
#include "render/framebuffer.h"
#include "resources/model.h"
#include "resources/paper_doll.h"
#include "resources/strings.h"
namespace earthsiege2 {
enum class status_font {
  white = 1,
  red,
  green,
  blue
};
struct status_label {
  status_font face{status_font::white};
  std::string text;
};
struct status_subject {
  bool present{false};
  bool own{false};
  bool squadmate{false};
  bool destroyed{false};
  bool immobile{false};
  bool shields_down{false};
  bool flyer{false};
  int kind{0};
  int side{0};
  int damage{0};
  int silhouette{0};                                                           // native class: 0 HERC, 1/3 structure, 2 flyer
  vec3<int32_t> position{};
  std::string name;
  std::array<int16_t, 42> readouts{};
  std::optional<int> target_component;
};
struct status_art {
  diagram_view const *diagram{nullptr};
  vec2<int> silhouette_size{};
};
struct status_drawing {
  // Native painter calls, in order: fill, sprite, recolour, outline. Sprite bank 0 is the
  // selected chassis; 1/2/3 are BASES/VEHICLES/FLYERS.
  int kind{0};
  rectangle area{};
  int bank{0};
  int image{0};
  int key{0};
  int colour{0};
  int mode{0};
};
struct status_page {
  std::array<status_label, 5> labels{{{status_font::white, {}},
                                      {status_font::red, {}},
                                      {status_font::white, {}},
                                      {status_font::red, {}},
                                      {status_font::red, {}}}};
  std::vector<status_drawing> drawing;
};
auto diagram_condition(int damage)->int;
auto status_region_damage(int region, bool flyer, std::span<int16_t const, 42> readings)->int;
auto diagram_tint(int damage, int mode, int key, std::span<uint8_t const, 27> colours)->int;
void recolour_diagram(framebuffer &frame, rectangle area, int key, int tint, int mode, int background);
void paint_status(status_page &page, status_subject const &subject, status_art const &art,
                  vec3<int32_t> const &viewer, rectangle viewport, bool scrambled,
                  std::span<uint8_t const, 27> colours,
                  std::vector<std::vector<attributed_string>> const &strings);
struct status_latch {
  int subject{-1};
  bool hold_armed{false};
  bool scrambled{false};
  bool scramble_requested{false};
  uint32_t hold_deadline{0};
  uint32_t scramble_deadline{0};
  void retain(int parked, bool neutralised, uint32_t now);
  void update_scramble(uint32_t now);
};
} // namespace earthsiege2

#pragma once
#include <array>
#include <span>
#include <vector>
#include "simulation/random_state.h"
namespace earthsiege2 {
struct panel_power {
  bool armed{}, done{};
  uint32_t start{};
  void arm(uint32_t now);
  auto charge(uint32_t now, int value)->int;
  auto shields(uint32_t now, std::array<int, 2> values)->std::array<int, 2>;
  auto heading(uint32_t now, uint16_t value)->uint16_t;
};
struct cockpit_power {
  std::array<panel_power, 10> rows;
  panel_power shield, hud, mfd;
  uint32_t start{1};
  bool complete{};
  explicit cockpit_power(bool flyer = false);
  void tick(uint32_t now, unsigned mask = 8191);
};
struct panel_sequence_frame {
  int image;
  uint32_t hold;
};
struct panel_sequence {
  std::vector<std::vector<panel_sequence_frame>> sets;
  int state{}, sequence{}, cursor{}, painted{-1};
  uint32_t start{}, elapsed{}, deadline{};
  auto select(int index)->bool;
  void begin(uint32_t now);
  auto step(uint32_t now, bool repaint = false)->bool;
  auto image() const->int;
};
struct panel_dropout {
  bool dark{}, previous{};
  uint32_t deadline{};
  std::array<int, 4> ranges{180, 360, 180, 360};
  std::array<int, 2> selectors{0, 1};
  void tick(int condition, uint32_t now, random_state &random, panel_sequence *sequence = nullptr);
};
auto weapon_dropout_sequence()->panel_sequence;
auto scanner_power_sequence()->panel_sequence;
auto mfd_dropout_sequences()->std::array<panel_sequence, 3>;
auto hud_dropout_ranges(int condition)->std::array<int, 4>;
auto mfd_dropout_ranges(int condition)->std::array<int, 4>;
struct weapon_panel_input {
  int kind{-1}, charge{};                                                      // -1 absent, 0 energy, 1 turbo, 2 ammunition, 3 other pod
};
struct weapon_panel_picture {
  bool armed{true}, dark{};
  int wipe{-1}, charge{};
};
class cockpit_panels {
  cockpit_power power_;
  std::array<panel_dropout, 10> row_faults;
  std::array<panel_sequence, 10> row_wipes;
  panel_dropout mfd_fault, hdd_fault, hud_fault;
  std::array<panel_sequence, 3> mfd_wipes;
  panel_sequence radar;
  uint32_t radar_deadline{};
  int mfd_set{};

public:
  std::array<weapon_panel_picture, 10> rows;
  std::array<int, 2> shields{};
  uint16_t heading{};
  bool hud_dark{}, hdd_dark{}, mfd_blocked{}, mfd_ready{};
  bool shield_armed{}, shield_filling{};
  int scanner_frame{-1}, mfd_wipe{-1};
  explicit cockpit_panels(bool flyer = false);
  auto diagnostics() const->std::array<std::array<int32_t, 4>, 13>;
  void update(uint32_t now, int view, bool transition, int mode, int sensor,
              std::span<weapon_panel_input const, 10> weapons, std::array<int, 2> facings,
              uint16_t real_heading, random_state &random);
};
} // namespace earthsiege2

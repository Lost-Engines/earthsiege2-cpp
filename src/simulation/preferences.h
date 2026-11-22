#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>
namespace earthsiege2 {
using game_options = std::array<uint8_t, 54>;
auto default_options()->game_options;
auto load_options(std::filesystem::path const &file, game_options fallback = default_options())
->game_options;
void save_selected_options(std::filesystem::path const &file, game_options const &options,
                           std::span<int const> indices);
inline std::array constexpr preference_indices{0, 1, 2, 3, 7, 8, 9, 10, 11};
struct joystick_capabilities {
  bool present{false};
  int buttons{0};
  bool throttle{false};
  bool rudder{false};
  bool hat{false};
};
class preference_panel_state {
  game_options &options;
  bool voice;

public:
  std::array<int, 11> states;
  int focus{0};
  int selected{-1};
  bool done{false};
  bool controls_requested{false};
  preference_panel_state(game_options &values, bool sound, bool speech);
  void click(int row, bool right = false);
  void controls_returned();
};
auto button_actions(bool razor, int button)->std::span<uint8_t const>;
class controls_panel_state {
  game_options &options;
  joystick_capabilities capabilities;
  std::array<int, 8> slots{};
  int highlight{-1};

public:
  bool razor;
  std::array<int, 14> states;
  int focus{0};
  int selected{-1};
  bool done{false};
  controls_panel_state(game_options &values, bool flyer, joystick_capabilities device);
  auto base() const->int {
    return razor ? 25 : 13;
  }
  auto available(int row) const->bool;
  void click(int row, bool right = false);
  void button(int index);
  auto saved_indices() const->std::vector<int>;
};
} // namespace earthsiege2

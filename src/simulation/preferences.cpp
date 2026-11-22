#include "preferences.h"
#include <algorithm>
#include <fstream>
#include <numeric>
#include "resources/binary_reader.h"
namespace earthsiege2 {
auto default_options()->game_options {
  game_options o{1, 1, 2, 2, 0, 0, 0, 2, 1, 4, 2, 2};
  o[37] = o[38] = o[40] = 1;
  return o;
}
auto load_options(std::filesystem::path const &file, game_options fallback)->game_options {
  if(!file.empty() && std::filesystem::exists(file)) {
    auto data = read_file(file);
    if(data.size() == fallback.size()) {
      std::copy(data.begin(), data.end(), fallback.begin());
    }
  }
  return fallback;
}
void save_selected_options(std::filesystem::path const &file, game_options const &options,
                           std::span<int const> indices) {
  if(file.empty()) {
    return;
  }
  auto merged = load_options(file, options);
  for(auto index : indices) {
    merged.at(index) = options.at(index);
  }
  if(!file.parent_path().empty()) {
    std::filesystem::create_directories(file.parent_path());
  }
  auto temporary = file;
  temporary += ".tmp";
  std::ofstream out{temporary, std::ios::binary | std::ios::trunc};
  out.write(reinterpret_cast<char const *>(merged.data()), merged.size());
  out.close();
  if(!out) {
    throw std::runtime_error{"cannot write " + temporary.string()};
  }
  std::filesystem::rename(temporary, file);
}
preference_panel_state::preference_panel_state(game_options &values, bool sound, bool speech)
    : options{values},
      voice{speech} {
  states.fill(3);
  states[9] = states[10] = 0;
  if(!sound) {
    std::fill_n(states.begin(), 4, 2);
  }
}
void preference_panel_state::click(int row, bool right) {
  if(row < 0 || row >= 11 || states[row] == 2) {
    return;
  }
  focus = row;
  if(row < 9) {
    if(selected >= 0) {
      states[selected] = 3;
    }
    states[row] = 0;
    selected = row;
    auto &v{options[preference_indices[row]]};
    if(row == 0 || row == 1 || row == 5) {
      v ^= 1;
    } else if((row != 2 && row != 3) || voice) {
      int count = row == 6 ? 5 : 3;
      bool back = right && (row == 4 || row == 6);
      v = uint8_t(back ? (v ? int(v) - 1 : count - 1) : (int(v) + 1 >= count ? 0 : int(v) + 1));
    }
  } else if(row == 9) {
    controls_requested = true;
  } else {
    done = true;
  }
}
void preference_panel_state::controls_returned() {
  controls_requested = false;
  focus = 10;
}
// DBSIM's two eight-row tables. Walking rows are not a single alternating pair.
auto button_actions(bool razor, int button)->std::span<uint8_t const> {
  static uint8_t constexpr lists[2][8][13]{{{1},
                                            {2, 8, 4, 3, 6, 13, 16, 18, 19, 9, 10, 5},
                                            {2, 8, 4, 3, 6, 13, 16, 18, 19, 9, 7, 5},
                                            {2, 3, 6, 13, 16, 18, 20, 10, 7, 5, 11, 14},
                                            {6, 7, 11, 12, 14, 4, 3, 16, 18, 19, 9, 10},
                                            {13, 8, 11, 12, 14, 4, 3, 16, 18, 20, 9, 10},
                                            {6, 7, 11, 12, 14, 4, 3, 16, 18, 19, 9, 10},
                                            {13, 8, 11, 12, 14, 4, 3, 16, 18, 20, 9, 10}},
                                           {{1},
                                            {2, 8, 13, 16, 18, 19, 9, 10, 11, 12, 14, 15},
                                            {2, 8, 13, 16, 18, 20, 9, 10, 11, 12, 14, 15},
                                            {2, 8, 13, 16, 18, 19, 9, 10, 11, 12, 14, 15},
                                            {2, 8, 13, 16, 18, 20, 9, 10, 11, 12, 14, 15},
                                            {2, 8, 13, 16, 18, 19, 9, 10, 11, 12, 14, 15},
                                            {2, 8, 13, 16, 18, 20, 9, 10, 11, 12, 14, 15},
                                            {2, 8, 13, 16, 18, 19, 9, 10, 11, 12, 14, 15}}};
  if(button < 0 || button >= 8) {
    return {};
  }
  auto const &row{lists[razor][button]};
  return {row, std::find(std::begin(row), std::end(row), 0)};
}
controls_panel_state::controls_panel_state(game_options &values, bool flyer, joystick_capabilities device)
    : options{values},
      capabilities{device},
      razor{flyer} {
  states.fill(3);
  states[12] = states[13] = 0;
  for(int i{0}; i < 12; ++i) {
    if(!available(i)) {
      states[i] = 2;
    }
  }
  for(int i{0}; i < 8; ++i) {
    auto row = button_actions(razor, i);
    auto p = std::ranges::find(row, options[base() + 4 + i]);
    slots[i] = p == row.end() ? 0 : int(p - row.begin());
  }
}
auto controls_panel_state::available(int row) const->bool {
  if(row >= 12) {
    return true;
  }
  if(!capabilities.present) {
    return false;
  }
  return row == 0 || (row == 1 && capabilities.throttle) || (row == 2 && capabilities.rudder) ||
         (row == 3 && capabilities.hat) || (row >= 4 && row < 4 + capabilities.buttons);
}
void controls_panel_state::click(int row, bool right) {
  if(row < 0 || row >= 14 || !available(row)) {
    return;
  }
  if(row < 12) {
    if(highlight >= 0) {
      states[highlight] = 3;
    }
    highlight = row;
    states[row] = 0;
  }
  if(row == 13) {
    done = true;
  }
  if(!capabilities.present) {
    return;
  }
  if(row < 4) {
    auto &v{options[base() + row]};
    v = uint8_t(right ? (v ? int(v) - 1 : 2) : (v + 1 >= 3 ? 0 : v + 1));
    selected = -1;
  } else if(row < 12) {
    int b = row - 4;
    if(selected != b) {
      selected = b;
      return;
    }
    auto list = button_actions(razor, b);
    slots[b] = (slots[b] + int(list.size()) + (right ? -1 : 1)) % int(list.size());
    options[base() + row] = list[slots[b]];
  } else if(row == 12) {
    std::array<uint8_t, 12> constexpr walk{1, 0, 2, 2, 1, 2, 4, 6, 18, 19, 9, 10},
        fly{1, 0, 2, 2, 1, 2, 13, 14, 18, 19, 9, 10};
    auto const &rec{razor ? fly : walk};
    std::copy_n(rec.begin(), 4, options.begin() + base());
    for(int i{0}; i < 8; ++i) {
      auto list = button_actions(razor, i);
      auto p = std::ranges::find(list, rec[i + 4]);
      slots[i] = p == list.end() ? 0 : int(p - list.begin());
      options[base() + i + 4] = list[slots[i]];
    }
    selected = -1;
  }
}
void controls_panel_state::button(int index) {
  if(index >= 0 && index < 8) {
    click(index + 4);
  }
}
auto controls_panel_state::saved_indices() const->std::vector<int> {
  if(!capabilities.present) {
    return {};
  }
  std::vector<int> result(13);
  std::iota(result.begin(), result.end(), base() - 1);
  return result;
}
} // namespace earthsiege2

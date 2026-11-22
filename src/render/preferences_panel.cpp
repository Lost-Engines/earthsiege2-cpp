#include "preferences_panel.h"
#include <algorithm>
namespace earthsiege2 {
preferences_art::preferences_art(resource_store const &r)
    : plates{read_bitmaps(r.read("hba/prf_alrt.hba"))},
      controls{read_bitmaps(r.read("hba/ctl_alrt.hba"))},
      title{read_font(r.read("hfn/title.hfn"))},
      body{read_font(r.read("hfn/green6x8.hfn"))},
      texts{read_string_groups(r.read("str/prf_alrt.str"))},
      control_texts{read_string_groups(r.read("str/ctl_alrt.str"))} {
  faces = {read_font(r.read("hfn/active.hfn")), read_font(r.read("hfn/pushed.hfn")),
           read_font(r.read("hfn/inactive.hfn")), read_font(r.read("hfn/active.hfn"))};
  binary_reader colors{r.read("dat/colors.dat")};
  colors.seek(38);
  background = uint8_t(colors.integer<int16_t>());
}
void preferences_art::label(framebuffer &f, font const &face, std::string_view text, rectangle r,
                            bool centred, bool fill, int margin) const {
  if(fill) {
    f.fill(r, background);
  }
  int x = centred ? r.left + ((r.right - r.left) >> 1) - ((face.text_width(text) - 2) >> 1) : r.left + 4;
  f.text(face, text, x + margin, r.top + ((r.bottom - r.top) >> 1) + (int(face.ink_height) >> 1) + 1);
}
auto preferences_art::preference_button(int row)->rectangle {
  int x = row < 5 ? 18
          : row == 10 ? 450
                      : 312,
      y = row < 5 ? 36 + row * 24
          : row < 9 ? 36 + (row - 5) * 24
                    : 142;
  return {x, 300 + y, x + 132, 300 + y + 18};
}
auto preferences_art::control_button(int row)->rectangle {
  int x = row < 12 ? 16
          : row == 12 ? 180
                      : 274,
      y = row < 4 ? 28 + row * 24
          : row < 12 ? 136 + (row - 4) * 24
                     : 340,
      w = row < 4 ? 136
          : row < 12 ? 68
                     : 90;
  return {135 + x, 54 + y, 135 + x + w, 54 + y + 18};
}
auto preferences_art::hit(int x, int y, bool controls)->int {
  for(int i{0}; i < (controls ? 14 : 11); ++i) {
    if((controls ? control_button(i) : preference_button(i)).contains(x, y)) {
      return i;
    }
  }
  return -1;
}
void preferences_art::paint(framebuffer &f, game_options const &o, preference_panel_state const &s,
                            int pressed) const {
  f.clip({0, 0, 639, 479});
  f.image(plates[0], 0, 300, true);
  auto heading = texts.at(0).at(0).text;
  int width = title.text_width(heading);
  int left = (638 - width) >> 1;
  label(f, title, heading, {left, 300, left + width, 316});
  for(int i{0}; i < 11; ++i) {
    auto r = preference_button(i);
    int st = pressed == i ? 1 : s.states[i];
    f.image(plates.at(1 + st), r.left, r.top, true);
    label(f, faces[st], texts.at(1).at(i).text, r);
  }
  for(int i{0}; i < 9; ++i) {
    int v = o[preference_indices[i]];
    int group{2};
    if(i == 2 || i == 3) {
      group = 3;
    } else if(i == 4 || i >= 6) {
      group = 4;
      if(i != 6) {
        v *= 2;
      }
    }
    auto r = preference_button(i);
    r.left += 140;
    r.right = r.left + 126;
    r.top += 2;
    r.bottom = r.top + 14;
    label(f, body, texts.at(group).at(std::clamp(v, 0, int(texts.at(group).size()) - 1)).text, r, false,
          true);
  }
}
void preferences_art::paint(framebuffer &f, game_options const &o, controls_panel_state const &s,
                            int pressed) const {
  f.clip({0, 0, 639, 479});
  f.image(controls[0], 135, 54, true);
  auto heading = control_texts.at(s.razor ? 8 : 0).at(0).text;
  int width = title.text_width(heading);
  int left = 135 + ((370 - width) >> 1);
  label(f, title, heading, {left, 54, left + width, 70});
  for(int i{0}; i < 14; ++i) {
    auto r = control_button(i);
    int st = pressed == i ? 1 : s.states[i];
    f.image(controls.at((i < 4 ? 5 : i < 12 ? 1 : 9) + st), r.left, r.top, true);
    label(f, faces[st], control_texts.at(1).at(i).text, r);
  }
  for(int i{0}; i < 12; ++i) {
    if(s.available(i)) {
      auto r = control_button(i);
      r.left = 135 + (i < 4 ? 158 : 90);
      r.right = r.left + (i < 4 ? 194 : 128);
      r.top += 2;
      r.bottom = r.top + 14;
      auto const &g{control_texts.at(i < 4 ? (s.razor ? 9 : 4) + i : 2)};
      label(f, body, g.at(std::min<size_t>(o[s.base() + i], g.size() - 1)).text, r, false, true);
    }
  }
  label(f, title, control_texts.at(3).at(0).text, {361, 192, 489, 202}, true, false, 4);
  auto list = button_actions(s.razor, s.selected);
  for(int i{0}; i < 12; ++i) {
    label(f, body, i < int(list.size()) ? control_texts.at(2).at(list[i]).text : std::string_view{},
          {361, 206 + i * 14, 489, 216 + i * 14}, true, true, 4);
  }
}
} // namespace earthsiege2

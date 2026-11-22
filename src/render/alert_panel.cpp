#include "alert_panel.h"
namespace earthsiege2 {
namespace {
auto line(std::span<std::string const> text, int i)->std::string {
  return i >= 0 && size_t(i) < text.size() ? text[i] : std::string{};
}
void label(framebuffer &f, font const &face, std::string_view text, rectangle r) {
  int x = r.left + ((r.right - r.left) >> 1) - ((face.text_width(text) - 2) >> 1);
  f.text(face, text, x, r.top + ((r.bottom - r.top) >> 1) + (int(face.ink_height) >> 1) + 1);
}
} // anonymous namespace
auto mission_objective_lines(mission_script const &script, std::span<std::string const> text)
->std::vector<std::string> {
  std::vector<std::string> result;
  for(auto const &r : script.table(mission_block::objective_text)) {
    if(!r.empty()) {
      result.push_back(line(text, r[0]));
    }
  }
  return result;
}
auto outstanding_objective_lines(mission_script const &script, std::span<std::string const> text, int index)
->std::optional<std::vector<std::string>> {
  auto const &rows{script.table(mission_block::objectives)};
  if(index < 0 || size_t(index) >= rows.size() || rows[index].size() < 7 || text.empty()) {
    return {};
  }
  int start = rows[index][6];
  std::vector<std::string> result;
  for(int i{0}; i < 3; ++i) {
    result.push_back(line(text, start + i));
  }
  result.emplace_back();
  return result;
}
alert_art::alert_art(resource_store const &r)
    : plates{read_bitmaps(r.read("hba/gnl_alrt.hba"))},
      buttons{read_bitmaps(r.read("hba/alert.hba"))},
      objectives{read_bitmaps(r.read("hba/obj_alrt.hba"))},
      title{read_font(r.read("hfn/title.hfn"))},
      body{read_font(r.read("hfn/green6x8.hfn"))},
      yellow{read_font(r.read("hfn/cpylw.hfn"))},
      faces{read_font(r.read("hfn/active.hfn")), read_font(r.read("hfn/pushed.hfn"))},
      strings{read_string_groups(r.read("str/gnl_alrt.str"))},
      objective_strings{read_string_groups(r.read("str/obj_alrt.str"))} {}
auto alert_art::bounds(int status)->rectangle {
  int w = status < 0 ? 630 : status < 2 ? 178 : 444;
  int h = status < 0 ? 278 : status < 2 ? 68 : 218;
  int x = (640 - w) / 2;
  int y = (480 - h) / 2;
  return {x, y, x + w, y + h};
}
auto alert_art::button(alert_panel_state const &s, int row)->rectangle {
  auto r = bounds(s.status);
  int x = s.status < 0 ? 254 : s.status < 2 ? 28 : s.count == 1 ? 160 : row ? 240 : 82;
  int y = s.status < 0 ? 186 : s.status < 2 ? (s.count == 1 ? 24 : row ? 42 : 16) : 160;
  int w = s.status < 0 ? 120 : 122;
  int h = s.status < 0 ? 20 : 18;
  return {r.left + x, r.top + y, r.left + x + w, r.top + y + h};
}
auto alert_art::hit(alert_panel_state const &s, int x, int y)->int {
  for(int i{0}; i < s.count; ++i) {
    if(button(s, i).contains(x, y)) {
      return i;
    }
  }
  return -1;
}
void alert_art::paint(framebuffer &f, alert_panel_state const &s,
                      std::optional<std::vector<std::string>> const &text, int pressed) const {
  f.clip({0, 0, 639, 479});
  auto r = bounds(s.status);
  f.image(s.status < 0 ? objectives[0] : plates[s.status < 2 ? 1 : 0], r.left, r.top, true);
  auto const &heading{s.status < 0 ? objective_strings.at(0).at(0).text : strings.at(0).at(s.status).text};
  int width = title.text_width(heading);
  int left = r.left + ((r.right - r.left - width) >> 1);
  label(f, title, heading, {left, r.top, left + width, r.top + 16});
  if(s.status < 0) {
    int row{0};
    if(text) {
      for(auto const &v : *text) {
        if(v.empty()) {
          continue;
        }
        // Native objective labels use the absolute X rect as panel-local coordinates.
        label(f, yellow, v, {2 * r.left, r.top + 34 + row * 20, r.left + r.right, r.top + 54 + row * 20});
        if(++row == 7) {
          break;
        }
      }
    }
  } else if(s.status >= 2) {
    std::vector<std::string> lines;
    if(s.status == 5 && text) {
      lines = *text;
    } else {
      for(int i{0}; i < 4; ++i) {
        lines.push_back(strings.at(2).at(s.status * 4 + i).text);
      }
    }
    int count{0};
    while(count < int(lines.size()) && count < 4 && !lines[count].empty()) {
      ++count;
    }
    for(int i{0}; i < count; ++i) {
      int top = r.top + 60 + (i + (count == 1 ? 1 : 0)) * 20;
      label(f, body, lines[i], {r.left + 100, top, r.left + 344, top + 20});
    }
  }
  for(int i{0}; i < s.count; ++i) {
    auto b = button(s, i);
    int st = pressed == i ? 1 : s.states[i];
    f.image(buttons.at(st), b.left, b.top, true);
    label(f, faces.at(st),
          s.status < 0 ? objective_strings.at(1).at(0).text : strings.at(1).at(s.status * 2 + i).text, b);
  }
}
} // namespace earthsiege2

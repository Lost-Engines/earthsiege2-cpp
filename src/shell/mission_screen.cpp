#include <algorithm>
#include "frontend.h"
#include "resources/strings.h"
namespace earthsiege2 {
namespace {
auto wrap_text(std::string text, font const &face, int width)->std::vector<std::string> {
  std::vector<size_t> starts{0};
  size_t last_break{0};
  auto line{[&](size_t start){
    size_t end = text.find('\0', start);
    return text.substr(start, end == std::string::npos ? end : end - start);
  }};
  for(size_t p{0}; p < text.size(); ++p) {
    unsigned char c = text[p];
    if(c == '\n') {
      text[p] = '\0';
      starts.push_back(p + 1);
      last_break = p;
    } else if(c < ' ') {
      text[p] = ' ';
    } else if(c == ' ') {
      text[p] = '\0';
      size_t next = p;
      if(width < face.text_width(line(starts.back()))) {
        if(text[last_break] == ' ') {
          text[last_break] = '\0';
        }
        starts.push_back(last_break + 1);
        next = last_break;
      }
      last_break = next;
      text[p] = ' ';
    }
  }
  if(width < face.text_width(line(starts.back()))) {
    text[last_break] = '\0';
    starts.push_back(last_break + 1);
  }
  std::vector<std::string> result;
  for(auto start : starts) {
    result.push_back(line(start));
  }
  return result;
}
} // anonymous namespace
void shell_frontend::paint_tabs(framebuffer &frame, int selected) {
  frame.fill({0, 30, 639, 479}, 0x10);
  auto const &tabs{art("dba/mnu_bttn.dba")};
  {
    clip_scope clip{frame, {7, 4, 23, 27}};
    frame.image(art("dba/online.dba").at(0), 7, 4);
    frame.text(tab_face, "?", 7 + (16 - tab_face.text_width("?")) / 2,
               4 + (int(tab_face.height) + 24) / 2 - 1);
  }
  hits.push_back({15, {7, 4, 23, 27}, true});
  for(int i{0}; i < 8; ++i) {
    rectangle r{25 + 76 * i, 4, 99 + 76 * i, 27};
    clip_scope clip{frame, r};
    bool lit = i == selected;
    frame.image(tabs.at(lit ? 2 : 1), r.left, r.top);
    int x = r.left + (r.right - r.left - tab_face.text_width(caption(0x13 + i))) / 2;
    int y = r.top + (int(tab_face.height) + r.bottom - r.top + 1) / 2 + (lit ? 1 : -1);
    frame.text(tab_face, caption(0x13 + i), x, y);
    if(campaign_mode || (i != 3 && i != 4 && i != 5)) {
      hits.push_back({400 + i, r, true});
    }
  }
}
void shell_frontend::paint_mission(framebuffer &frame, shell_painter &ui) {
  using align = text_alignment;
  if(mission_inactive) {
    paint_tabs(frame, -1);
    return;
  }
  int stage = game.career.stage;
  bool debrief = !campaign_map && mission_text_view == 4;
  current_palette =
      read_palette(resources.read(campaign_map ? (stage >= 5 ? "dpl/cam_moon.dpl" : "dpl/cam_er.dpl")
                                               : std::string(debrief ? "dpl/db_w" : "dpl/br_w") +
                                                     std::to_string(std::clamp(stage, 1, 5)) + ".dpl",
                                  program::shell));
  paint_tabs(frame, 7);
  rectangle constexpr telecomm{7, 43, 275, 299};
  rectangle constexpr map_panel{279, 43, 632, 299};
  rectangle constexpr button_bar{7, 433, 632, 473};
  auto panel{[&](rectangle r, std::string_view title, bool hatch, uint8_t face){
    ui.titled(r, 0x27, face, 16, 19, 38, 315, true, hatch);
    ui.text({r.left, r.top, r.right, r.top + 19}, title, align::centre);
  }};
  panel(telecomm, caption(0xb0), false, 0x24);
  {
    clip_scope clip{frame, inside(telecomm, {10, 20, 249, 256})};
    frame.image(art("dba/terradef.dba").at(0), 17, 63);
  }
  panel(map_panel,
        campaign_map ? caption(0x76 + stage) + " " + caption(0x7c) : caption(debrief ? 0xb9 : 0xb3), true,
        0x25);
  rectangle summary{7, 307, 632, campaign_map ? 476 : 423};
  panel(summary, caption(0xaf), false, 0x24);
  std::string text;
  if(campaign_map) {
    rectangle grid = inside(map_panel, {11, 24, 305, 249});
    ui.panel(grid, 0x22);
    {
      clip_scope clip{frame, grid};
      frame.image(art(stage >= 5 ? "dba/th_moon.dba" : "dba/th_earth.dba").at(0), grid.left, grid.top, true);
    }
    auto groups = read_string_groups(resources.read("eng/campaign.str", program::shell));
    if(stage > 0) {
      text = groups.at(0).at(stage - 1).text;
    }
  } else {
    if(debrief) {
      paint_report(ui);
      text = debrief_text;
    } else {
      if(!map) {
        map.emplace(resources, current_mission().script, std::max(1, int(game.strength)));
      }
      map->draw(frame);
      auto append{[&](auto const &indices){
        for(auto index : indices) {
          if(index >= 0 && size_t(index) < mission->text.size()) {
            text += mission->text[index];
          }
        }
      }};
      if(mission_text_view == 1) {
        append(game.career.briefing);
      } else if(mission_text_view == 2) {
        append(game.career.objectives);
      } else {
        append(game.career.intelligence);
      }
      ui.panel(button_bar, 0x22);
      rectangle constexpr buttons[]{
          {14, 16, 150, 35}, {157, 16, 293, 35}, {301, 16, 437, 35}, {490, 16, 611, 35}};
      int constexpr captions[]{0xb4, 0xb6, 0xb7, 0xb8};
      for(int i{0}; i < 4; ++i) {
        control(ui, inside(button_bar, buttons[i]), 420 + i, caption(captions[i]), true,
                i + 1 == mission_text_view ? 0x20 : 0x22);
      }
    }
    int constexpr tops[]{24, 62, 100, 138, 181, 219, 24, 81};
    int constexpr idle[]{1, 3, 10, 11, 7, 5, 1, 3};
    int constexpr active[]{0, 2, 8, 9, 6, 4, 0, 2};
    auto const &arrows{art("dba/miss_arw.dba")};
    for(int i = debrief ? 6 : 0; i < 8; ++i) {
      int x = i < 6 ? 311 : 583;
      int id = i < 6 ? 430 + i : 424 + i - 6;
      auto r = inside(i < 6 ? map_panel : summary, {x, tops[i], x + 30, tops[i] + 30});
      {
        clip_scope clip{frame, r};
        frame.image(arrows.at(pressed == id ? active[i] : idle[i]), r.left, r.top);
      }
      hits.push_back({id, r});
    }
  }
  int line_width = campaign_map ? 603 : 565;
  int per_page = (campaign_map ? 147 : 94) / int(face.height);
  auto lines = wrap_text(text, face, line_width);
  int pages = int(lines.size()) / per_page + (int(lines.size()) + 1 != per_page);
  mission_text_page = std::clamp(mission_text_page, 0, std::max(0, pages - 1));
  for(int i{0}; i < per_page && size_t(i + mission_text_page * per_page) < lines.size(); ++i) {
    int y = summary.top + 21 + i * face.height;
    ui.text({17, y, 17 + line_width, y + int(face.height)}, lines[i + mission_text_page * per_page],
            align::left, 0x28, 0x10);
  }
}
void shell_frontend::launch() {
  auto machine{[&](pilot_record const &p)->hangar_machine const * {
    return p.bay >= 0 && p.bay < 8 && game.hangar[p.bay] ? &*game.hangar[p.bay] : nullptr;
  }};
  auto armed{[](hangar_machine const *h){
    return h &&
           std::any_of(h->mounts.begin(), h->mounts.end(), [](auto const &m){return m && m->weapon < 29;});
  }};
  auto h = machine(game.player);
  launch_refusal = game.player.bay < 0 ? 2 : !h || !deployable(*h) ? 0 : !armed(h) ? 1 : -1;
  if(launch_refusal < 0) {
    for(int row{1}; row < game.positions; ++row) {
      if(auto p = pilot_at_position(game, row); p && p->active && !armed(machine(*p))) {
        launch_refusal = 3;
        break;
      }
    }
  }
  if(launch_refusal >= 0) {
    return;
  }
  last_handoff = export_squad(game);
  simulator_flags = game.flags;
  save_current();
  pending = shell_action::mission;
}
void shell_frontend::paint_launch_refusal(shell_painter &ui) {
  using align = text_alignment;
  hits.clear();
  rectangle r{177, 103, 466, 198};
  ui.titled(r, 0x15, 0x25, 0x10, 20, 100, 189, true);
  ui.text({r.left, r.top, r.right, r.top + 20}, caption(0x13b), align::centre);
  for(int i{0}; i < 2; ++i) {
    ui.text(inside(r, {5, 30 + 14 * i, 279, 43 + 14 * i}), caption(0x13c + 2 * launch_refusal + i),
            align::centre);
  }
  control(ui, inside(r, {95, 69, 195, 84}), 960, caption(0x144));
}
} // namespace earthsiege2

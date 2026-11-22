#include "frontend.h"
#include <algorithm>
#include <format>
#include <fstream>
#include <stdexcept>
#include <utility>
#include "resources/binary_writer.h"
#include "resources/strings.h"
#include "simulation/preferences.h"
namespace earthsiege2 {
namespace {
using align = text_alignment;
rectangle constexpr main_panel{144, 173, 482, 312}, registration_panel{206, 198, 434, 324},
    practice_panel{77, 162, 562, 368};
rectangle constexpr registration_box{209, 221, 431, 292}, name_box{216, 241, 424, 259},
    name_field{217, 242, 423, 258};
void write_file(std::filesystem::path const &path, std::span<uint8_t const> data) {
  std::filesystem::create_directories(path.parent_path());
  auto temporary = path;
  temporary += ".tmp";
  std::ofstream stream{temporary, std::ios::binary | std::ios::trunc};
  stream.write(reinterpret_cast<char const *>(data.data()), static_cast<std::streamsize>(data.size()));
  stream.close();
  if(!stream) {
    throw std::runtime_error{"cannot write " + temporary.string()};
  }
  std::filesystem::rename(temporary, path);
}
auto read_text(bytes data)->std::vector<std::string> {
  auto groups = read_string_groups(data);
  std::vector<std::string> result;
  if(!groups.empty()) {
    for(auto &value : groups[0]) {
      result.push_back(std::move(value.text));
    }
  }
  return result;
}
} // anonymous namespace
shell_frontend::shell_frontend(resource_store const &source, std::filesystem::path destination, int16_t seed)
    : resources{source},
      catalog{source},
      economy{source, catalog},
      pictures{source},
      random{seed},
      directory{std::move(destination)},
      face{read_font(source.read("dfn/font2.dfn", program::shell))},
      tab_face{read_font(source.read("dfn/black.dfn", program::shell))},
      strings{read_indexed_strings(source.read("eng/estext.bin", program::shell))},
      current_palette{read_palette(source.read("dpl/palette.dpl", program::shell))} {
  weapon_descriptions = read_indexed_strings(resources.read("eng/wpn_desc.bin", program::shell));
  weapon_information = read_indexed_strings(resources.read("eng/wpn_info.bin", program::shell));
  weapon_names = read_indexed_strings(resources.read("eng/weapons.bin", program::shell));
  // Untouched DATA/PREFS.CFG from the v1.1 disc. Practice starts with both aids on.
  preferences = load_options(directory / "prefs.cfg");
  practice.skill = std::min<int>(preferences[39], 3);
  practice.night = preferences[41] != 0;
  practice.unlimited = preferences[37] != 0;
  practice.invulnerable = preferences[38] != 0;
  for(int i{0}; i < 10; ++i) {
    slot_labels[i] = std::format("{:2}. EMPTY", i + 1);
    auto path = directory / "sav" / ("game_" + std::to_string(i) + ".sav");
    if(std::filesystem::exists(path)) {
      slot_games[i] = read_save(read_file(path));
    }
  }
  slot_labels[10] = "RESUME";
  slot_labels[11] = "TRAINING";
  if(std::filesystem::exists(directory / "sav/gamefile.str")) {
    auto data = read_file(directory / "sav/gamefile.str");
    binary_reader file{data, "save slot index"};
    file.integer<uint32_t>();
    for(int group{0}; group < 2; ++group) {
      auto count = file.integer<uint16_t>();
      if(count != 12) {
        file.fail("expected twelve slots");
      }
      for(int i{0}; i < 12; ++i) {
        binary_reader value{file.take(file.integer<uint16_t>()), "slot label"};
        auto name = value.cstring();
        file.integer<uint8_t>();
        if(group) {
          slot_labels[i] = std::move(name);
        }
      }
    }
  }
  have_autosave = std::filesystem::exists(directory / "sav/game_r.sav") &&
                  std::filesystem::exists(directory / "sav/script10.dat");
}
auto shell_frontend::art(std::string const &name)->std::vector<bitmap> const & {
  auto it = images.find(name);
  if(it == images.end()) {
    it = images.emplace(name, read_bitmaps(resources.read(name, program::shell))).first;
  }
  return it->second;
}
auto shell_frontend::caption(size_t id) const->std::string const & {
  return strings.at(id);
}
void shell_frontend::change_page(shell_page value) {
  page = value;
  pressed = -1;
  hits.clear();
  name_focus = value == shell_page::registration;
  if(value == shell_page::mission && campaign_map && game.career.stage > 0) {
    int stage = game.career.stage;
    movies.push_back({stage + 0x45, {21, 86, 259, 264}});
    movies.push_back({stage + 0x4a, {290, 67, 584, 292}, true});
    mission_inactive = false;
  }
}
void shell_frontend::control(shell_painter &ui, rectangle r, int id, std::string_view label, bool enabled,
                             uint8_t border, uint8_t colour) {
  ui.button(r, enabled ? border : 0x26, label, enabled ? colour : 0x26, enabled && pressed == id);
  if(enabled) {
    hits.push_back({id, r});
  }
}
void shell_frontend::readout(shell_painter &ui, rectangle r, std::string_view value) {
  // Refresh handlers repaint the embedded Text with its own baseline.
  ui.button(r, 0x13);
  ui.text({r.left + 1, r.top, r.right, r.bottom}, value, align::centre, 0x17, 0x10);
}
void shell_frontend::heading(shell_painter &ui, rectangle r, size_t title, int first, int last,
                             uint8_t border) {
  ui.titled(r, border, 0x25, 0x10, 19, first, last);
  ui.text({r.left, r.top, r.right, r.top + 19}, caption(title), align::centre);
}
void shell_frontend::paint_main(shell_painter &ui) {
  heading(ui, main_panel, 2, 110, 228);
  int constexpr ids[2][5] = {{3, 4, 5, 6, 15}, {7, 10, 11, 13, 14}};
  for(int column{0}; column < 2; ++column) {
    for(int row{0}; row < 5; ++row) {
      int x = column ? 173 : 11;
      int y = 28 + 22 * row;
      int id = ids[column][row];
      control(ui, inside(main_panel, {x, y, x + 153, y + 15}), id, caption(id), id != 5 || have_autosave);
    }
  }
}
void shell_frontend::paint_registration(shell_painter &ui, uint32_t ticks) {
  heading(ui, registration_panel, 0x30, 63, 166, 0x27);
  ui.framed(registration_box, 0x15, 0x25);
  ui.text(inside(registration_box, {7, 6, 215, 15}), caption(0x31), align::centre);
  ui.button(name_box, 0x22);
  ui.edit(name_field, pilot_name, 0x29, name_focus && ((ticks / 500) & 1));
  hits.push_back({100, name_field, true});
  readout(ui, inside(registration_box, {114, 43, 216, 61}), caption(0x35 + skill));
  control(ui, inside(registration_box, {7, 44, 105, 59}), 101, caption(0x32));
  control(ui, inside(registration_panel, {10, 102, 108, 117}), 102, caption(0x33));
  auto accept = inside(registration_panel, {118, 102, 216, 117});
  if(!name_changed && pilot_name.empty()) {
    ui.button(accept, 0x22, caption(0x34), 0x26);
  } else {
    control(ui, accept, 103, caption(0x34), !pilot_name.empty());
  }
}
void shell_frontend::paint_practice(shell_painter &ui) {
  heading(ui, practice_panel, 0xf0, 170, 314);
  auto list = inside(practice_panel, {6, 26, 207, 173});
  ui.framed(list, 0x15, 0x10);
  ui.text(inside(list, {40, 4, 162, 16}), caption(0xf1), align::centre, 0x1a, 0x10);
  auto row{[&](int i){
    auto r = inside(list, {14, 21 + 12 * i, 200, 33 + 12 * i});
    ui.panel(r, 0x10);
    ui.text({r.left + 2, r.top, r.right, r.bottom}, caption(0xf2 + i), align::left,
            i == practice.mission ? 0x29 : 0x27, 0x10);
  }};
  for(int i{0}; i < 8; ++i) {
    if(i != practice.mission) {
      row(i);
    }
  }
  row(practice.mission);
  for(int i{0}; i < 8; ++i) {
    hits.push_back({200 + i, inside(list, {14, 21 + 12 * i, 200, 33 + 12 * i})});
  }
  auto box = inside(practice_panel, {212, 26, 479, 173});
  ui.framed(box, 0x15, 0x0f);
  ui.text(inside(box, {73, 6, 207, 18}), caption(0xfa), align::centre, 0x1a);
  int values[] = {0x128 + practice.invulnerable, 0x12a + practice.unlimited, 0x35 + practice.skill,
                  0x12c + practice.night, 0x6e + practice.chassis};
  for(int i{0}; i < 5; ++i) {
    int y = 29 + 22 * i;
    control(ui, inside(box, {6, y, 144, y + 15}), 210 + i, caption(0xfb + i),
            i != 4 || practice.mission >= 4);
    ui.text(inside(box, {147, y, 153, y + 15}), ":", align::centre, 0x28);
    readout(ui, inside(box, {157, y - 1, 260, y + 16}), caption(values[i]));
  }
  control(ui, inside(practice_panel, {86, 181, 184, 196}), 215, caption(0x100));
  control(ui, inside(practice_panel, {302, 181, 400, 196}), 216, caption(0x102));
}
void shell_frontend::paint_preferences(framebuffer &frame, shell_painter &ui) {
  rectangle p{114, 152, 540, 387};
  heading(ui, p, 0x103, 140, 283, 0x27);
  struct group {
    rectangle r;
    rectangle title;
    int caption;
    int option;
    std::vector<int> labels;
  };
  std::array groups{group{{12, 26, 208, 96}, {21, 6, 173, 18}, 0x106, 0, {0x116, 0x117}},
                    group{{218, 26, 414, 118}, {54, 6, 160, 18}, 0x107, 44, {0x113, 0x114, 0x115}},
                    group{{218, 126, 414, 196}, {44, 6, 170, 18}, 0x108, 45, {0x111, 0x112}},
                    group{{12, 104, 209, 174}, {44, 6, 170, 18}, 0x120, 4, {0x121, 0x122}},
                    group{{12, 182, 209, 228}, {53, 6, 173, 18}, 0x123, 6, {0x124, 0x125}}};
  for(size_t g{0}; g < groups.size(); ++g) {
    auto const &entry{groups[g]};
    auto b = inside(p, entry.r);
    ui.framed(b, 0x15, 15);
    ui.text(inside(b, entry.title), caption(entry.caption), g == 0 ? align::centre : align::left);
    for(size_t row{0}; row < entry.labels.size(); ++row) {
      int constexpr tops[]{28, 50, 72};
      int y = tops[row];
      rectangle label{5, row == 1 && g != 3 ? 51 : y, 170, y + 14};
      rectangle box{175, y, 193, y + 16};
      if(g == 4) {
        label = row ? rectangle{90, 28, 165, 42} : rectangle{10, 28, 55, 42};
        box = row ? rectangle{169, 26, 187, 42} : rectangle{57, 26, 75, 42};
      }
      ui.text(inside(b, label), caption(entry.labels[row]), align::left, 0x27);
      auto r = inside(b, box);
      bool tick = g == 0 ? preferences[row] != 0 : preferences[entry.option] == row;
      {
        clip_scope scope{frame, r};
        frame.image(art("dba/chk_box.dba").at(tick ? 0 : 1), r.left, r.top);
      }
      hits.push_back({300 + int(g) * 3 + int(row), r, true});
    }
  }
  control(ui, inside(p, {218, 206, 313, 221}), 320, caption(0x10b));
  control(ui, inside(p, {318, 206, 414, 221}), 321, caption(0x10c));
}
void shell_frontend::paint(framebuffer &frame, uint32_t ticks) {
  if(page != shell_page::mission) {
    current_palette = read_palette(resources.read("dpl/palette.dpl", program::shell));
  }
  hits.clear();
  frame.image(art("dbm/bay2a_84.dbm").at(0), 0, 0);
  shell_painter ui{frame, face};
  switch(page) {
  case shell_page::main:
    paint_main(ui);
    if(end_of_game) {
      paint_end_of_game(ui);
    }
    break;
  case shell_page::replay:
    paint_replay(ui);
    break;
  case shell_page::registration:
    paint_registration(ui, ticks);
    break;
  case shell_page::practice:
    paint_practice(ui);
    break;
  case shell_page::preferences:
    paint_preferences(frame, ui);
    break;
  case shell_page::mission:
    paint_mission(frame, ui);
    if(launch_refusal >= 0) {
      paint_launch_refusal(ui);
    }
    break;
  case shell_page::weapons:
  case shell_page::repair:
  case shell_page::build:
  case shell_page::armory:
  case shell_page::crew:
    {
    int tab = page == shell_page::weapons ? 2
              : page == shell_page::repair ? 3
              : page == shell_page::build ? 4
              : page == shell_page::armory ? 5
                                           : 6;
    current_palette =
        read_palette(resources.read(tab == 3 ? "dpl/palette.dpl" : "dpl/arming.dpl", program::shell));
    paint_tabs(frame, tab);
    if(tab != 5) {
      paint_squad(frame, ui);
    }
    if(tab == 2) {
      paint_weapons(frame, ui);
    }
    if(tab == 3) {
      paint_repair(frame, ui);
    }
    if(tab == 4) {
      paint_build(frame, ui);
    }
    if(tab == 5) {
      paint_armory(frame, ui);
    }
    if(tab == 6) {
      paint_crew(frame, ui);
    }
    if(scrap_dialog) {
      paint_scrap(ui);
    }
    break;
  }
  case shell_page::saves:
    paint_saves(ui, ticks);
    break;
  }
}
auto shell_frontend::hit_at(int x, int y) const->int {
  for(auto i = hits.rbegin(); i != hits.rend(); ++i) {
    if(i->rect.contains(x, y)) {
      return i->id;
    }
  }
  return -1;
}
void shell_frontend::move(int x, int y) {
  if(pressed != hit_at(x, y)) {
    pressed = -1;
  }
}
void shell_frontend::mouse(int x, int y, bool down, bool right) {
  int id = hit_at(x, y);
  if(down) {
    if((name_focus || save_focus) && right) {
      return;
    }
    if(!right) {
      name_focus = false;
      save_focus = false;
    }
    pressed = id;
    auto it = std::find_if(hits.begin(), hits.end(), [&](auto const &h){return h.id == id;});
    if(it != hits.end() && !it->press_action) {
      sounds.push_back(false);
    }
    if(it != hits.end() && it->press_action && !right) {
      fire(id, right);
      pressed = -1;
    }
  } else {
    int before = pressed;
    pressed = -1;
    if(before >= 0 && id == before) {
      fire(id, right);
    }
  }
}
void shell_frontend::type(std::string_view value) {
  if(page == shell_page::saves && renaming && save_focus) {
    for(unsigned char c : value) {
      if(c >= 'a' && c <= 'z') {
        c -= 32;
      }
      if(!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '^')) {
        continue;
      }
      auto next = save_name + char(c);
      if(next.size() < 90 && face.text_width(next) + 6 < 327) {
        save_name = std::move(next);
      }
    }
    return;
  }
  if(page != shell_page::registration || !name_focus) {
    return;
  }
  for(unsigned char c : value) {
    if(c >= 'a' && c <= 'z') {
      c -= 32;
    }
    if(!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ')) {
      continue;
    }
    auto next = pilot_name + char(c);
    if(next.size() < 30 && face.text_width(next) + 6 < name_field.right - name_field.left) {
      pilot_name = std::move(next);
    }
  }
  name_changed = true;
}
void shell_frontend::erase() {
  if(page == shell_page::saves && renaming && save_focus && save_name.size() > 4) {
    save_name.pop_back();
  }
  if(page == shell_page::registration && name_focus) {
    if(!pilot_name.empty()) {
      pilot_name.pop_back();
    }
    name_changed = true;
  }
}
void shell_frontend::enter() {
  name_focus = false;
  save_focus = false;
}
auto shell_frontend::take_action()->shell_action {
  auto a = pending;
  pending = shell_action::none;
  return a;
}
auto shell_frontend::colours() const->palette const & {
  return current_palette;
}
auto shell_frontend::current_page() const->shell_page {
  return page;
}
auto shell_frontend::current_game() const->saved_game const & {
  return game;
}
auto shell_frontend::current_mission() const->mission_compilation const & {
  if(!mission) {
    throw std::runtime_error{"no current mission"};
  }
  return *mission;
}
void shell_frontend::persist() {
  if(mission) {
    save_slot(game.career.stage > 0 ? 10 : 11);
  }
  save_preferences();
}
auto shell_frontend::start_music()->int {
  int result = preferences[5] ? 1 : 2;
  preferences[5] = preferences[5] ? 0 : 1;
  save_preferences();
  return result;
}
auto shell_frontend::options() const->std::array<uint8_t, 54> const & {
  return preferences;
}
auto shell_frontend::take_movies()->std::vector<shell_movie> {
  return std::exchange(movies, {});
}
auto shell_frontend::take_sounds()->std::vector<bool> {
  return std::exchange(sounds, {});
}
void shell_frontend::finish_campaign_map() {
  mission_inactive = true;
  campaign_map = false;
}
auto shell_frontend::mission_flags() const->std::array<int16_t, 1000> const & {
  return simulator_flags;
}
void shell_frontend::finish_mission(mission_results const &result, std::span<int16_t const, 1000> flags,
                                    bool debrief) {
  std::ranges::copy(flags, simulator_flags.begin());
  binary_writer counters;
  for(auto value : flags) {
    counters.integer(value);
  }
  write_file(directory / "mission.var", counters.take());
  write_file(directory / "results.dat", write_results(result));
  if(!debrief) {
    return;
  }
  restore_slot(campaign_mode ? 10 : 11);
  game.flags = simulator_flags;
  auto report = process_debrief(resources, catalog, economy, game, result, campaign_mode, preferences[44],
                                preferences[45] != 0, random);
  movies.clear();
  briefing_seen = false;
  mission_inactive = false;
  campaign_map = false;
  mission_text_view = 4;
  mission_text_page = 0;
  debrief_text.clear();
  if(game.state == 0 || game.state == 3) {
    change_page(shell_page::replay);
    return;
  }
  if(!campaign_mode || game.state == 1) {
    save_current();
    if(campaign_mode) {
      movies.push_back({0x53});
      movies.push_back({0x54});
    }
    change_page(shell_page::main);
    return;
  }
  report_figures[0] = caption(0x146 + result.outcome);
  report_figures[1] = std::to_string(result.salvage / 1000) + " " + caption(0x149);
  report_figures[2] = std::to_string(result.recovered_weapons.size() + report.weapons_granted);
  auto const &p{game.player};
  std::array<int, 3> own{p.herc_kills, p.base_kills, p.flyer_kills};
  std::array<int, 3> total = own;
  for(int row{1}; row < game.positions; ++row) {
    if(auto pilot = pilot_at_position(game, row); pilot && pilot->active) {
      total[0] += pilot->herc_kills;
      total[1] += pilot->base_kills;
      total[2] += pilot->flyer_kills;
    }
  }
  for(int i{0}; i < 3; ++i) {
    report_figures[3 + i * 2] = std::to_string(own[i]);
    report_figures[4 + i * 2] = std::to_string(total[i]);
  }
  report_figures[9] = std::to_string(report.pilots_lost);
  if(report.narrative) {
    auto const &n{*report.narrative};
    for(auto index : n.lines) {
      if(index >= 0 && size_t(index) < n.text.size()) {
        debrief_text += n.text[index];
      }
    }
    if(n.movie >= 0) {
      movies.push_back({n.movie, {21, 86, 259, 264}});
    }
  }
  mission = load_career_mission(resources, catalog, game, random);
  last_handoff = export_squad(game);
  map.reset();
  change_page(shell_page::mission);
}
void shell_frontend::queue_briefing() {
  if(!briefing_seen && game.career.movie >= 0) {
    movies.push_back({game.career.movie, {21, 86, 259, 264}});
  }
  briefing_seen = true;
}
void shell_frontend::reload_options() {
  preferences = load_options(directory / "prefs.cfg", preferences);
}
void shell_frontend::save_preferences() {
  write_file(directory / "prefs.cfg", preferences);
}
void shell_frontend::save_current() {
  save_slot(campaign_mode ? 10 : 11);
}
void shell_frontend::restore_current() {
  restore_slot(10);
}
void shell_frontend::save_slot(int index) {
  if(!mission) {
    return;
  }
  auto number = std::to_string(index);
  auto suffix = index < 10 ? number : index == 10 ? "r" : "t";
  write_file(directory / ("sav/script" + number + ".dat"), write_mission_script(mission->script));
  write_file(directory / ("sav/missn" + number + ".str"), write_mission_text(mission->text));
  if(last_handoff) {
    write_file(directory / ("sav/player" + number + ".mec"), write_squad(*last_handoff));
  }
  write_file(directory / ("sav/game_" + suffix + ".sav"), write_save(game));
  if(index < 10) {
    slot_games[index] = game;
  }
  if(index == 10) {
    have_autosave = true;
  }
  write_slot_index();
}
void shell_frontend::restore_slot(int index) {
  auto number = std::to_string(index);
  auto suffix = index < 10 ? number : index == 10 ? "r" : "t";
  map.reset();
  briefing_seen = false;
  campaign_map = true;
  game = read_save(read_file(directory / ("sav/game_" + suffix + ".sav")));
  restore_stock_order(game);
  mission.emplace();
  mission->script = read_mission_script(read_file(directory / ("sav/script" + number + ".dat")));
  mission->text = read_text(read_file(directory / ("sav/missn" + number + ".str")));
  auto handoff = directory / ("sav/player" + number + ".mec");
  last_handoff =
      std::filesystem::exists(handoff) ? std::optional{read_squad(read_file(handoff))} : std::nullopt;
  campaign_mode = game.career.stage > 0;
}
void shell_frontend::write_slot_index() {
  binary_writer body;
  body.integer(uint16_t{12});
  for(int i{0}; i < 12; ++i) {
    auto name = "GAME_" + (i < 10 ? std::to_string(i) : i == 10 ? "R" : "T") + ".SAV";
    body.integer(uint16_t(name.size() + 1));
    body.string(name);
    body.integer(uint8_t{});
  }
  body.integer(uint16_t{12});
  for(int i{0}; i < 12; ++i) {
    body.integer(uint16_t(slot_labels[i].size() + 1));
    body.string(slot_labels[i]);
    body.integer(uint8_t(i < 10 ? slot_games[i].has_value()
                         : i == 10 ? have_autosave
                                   : std::filesystem::exists(directory / "sav/game_t.sav")));
  }
  auto data = body.take();
  binary_writer output;
  output.integer(uint32_t(data.size()));
  output.append(data);
  write_file(directory / "sav/gamefile.str", output.take());
}
void shell_frontend::fire(int id, bool right) {
  if(id == 961) {
    end_of_game = false;
    return;
  }
  if(id == 962) {
    save_current();
    change_page(shell_page::main);
    return;
  }
  if(id == 963) {
    // The original reloads the autosave without rewriting the simulator's
    // mission.var. Its per-sortie slots are cleared when the mission loads.
    restore_slot(campaign_mode ? 10 : 11);
    pending = shell_action::mission;
    return;
  }
  if(id == 960) {
    launch_refusal = -1;
    return;
  }
  if(id >= 600) {
    fire_hangar(id, right);
    return;
  }
  if(id >= 402 && id <= 407) {
    visit_tab(id - 400);
    return;
  }
  if(id == 100) {
    name_focus = true;
    return;
  }
  if(id == 101) {
    skill = (skill + 1) % 4;
    return;
  }
  if(id == 102 || id == 215) {
    change_page(shell_page::main);
    return;
  }
  if(id == 103) {
    map.reset();
    briefing_seen = false;
    game = start_career(catalog, pilot_name, skill, random);
    mission = load_career_mission(resources, catalog, game, random);
    last_handoff = export_squad(game);
    campaign_mode = true;
    campaign_map = true;
    change_page(shell_page::mission);
    return;
  }
  if(id >= 200 && id < 208) {
    practice.mission = id - 200;
    int constexpr defaults[]{0, 0, 1, 8, 4, 2, 7, 3};
    practice.chassis = defaults[practice.mission];
    return;
  }
  if(id >= 210 && id <= 214) {
    int16_t *values[]{&practice.invulnerable, &practice.unlimited, &practice.skill, &practice.night,
                      &practice.chassis};
    int constexpr counts[]{2, 2, 4, 2, 9};
    auto &v{*values[id - 210]};
    v = (v + counts[id - 210] + (right ? -1 : 1)) % counts[id - 210];
    return;
  }
  if(id == 216) {
    preferences[37] = practice.unlimited;
    preferences[38] = practice.invulnerable;
    preferences[39] = practice.skill;
    preferences[40] = practice.chassis;
    preferences[41] = practice.night;
    preferences[42] = 0;
    save_preferences();
    mission = start_practice(resources, catalog, game, random, practice);
    campaign_mode = false;
    launch();
    return;
  }
  if(id >= 300 && id < 315) {
    int group = (id - 300) / 3;
    int value = (id - 300) % 3;
    if(group == 0) {
      preferences[value] = !preferences[value];
    } else {
      int constexpr options[]{0, 44, 45, 4, 6};
      preferences[options[group]] = value;
    }
    return;
  }
  if(id == 320 || id == 321) {
    if(id == 320) {
      preferences = prior_preferences;
    } else {
      save_preferences();
    }
    change_page(shell_page::main);
    return;
  }
  if(id >= 500 && id < 510) {
    if(!renaming) {
      selected_slot = id - 500;
    }
    save_focus = renaming;
    return;
  }
  if(id == 510) {
    renaming = false;
    save_focus = false;
    selected_slot = -1;
    return;
  }
  if(id == 511) {
    slot_labels.at(selected_slot) = save_name;
    save_slot(selected_slot);
    renaming = false;
    save_focus = false;
    return;
  }
  if(id == 512) {
    renaming = true;
    save_focus = true;
    save_name = std::format("{:2}. ", selected_slot + 1);
    return;
  }
  if(id == 513) {
    restore_slot(selected_slot);
    save_current();
    campaign_map = true;
    change_page(shell_page::mission);
    return;
  }
  if(id == 514) {
    change_page(save_return);
    return;
  }
  if(id >= 430 && id < 436) {
    if(map) {
      map->move(id - 430);
    }
    return;
  }
  switch(id) {
  case 3:
    {
    practice_options options{
      .mission = int16_t(8 + instant),
                             .chassis = int16_t(std::array{5, 7, 3}[instant]),
                             .skill = practice.skill,
                             .night = practice.night,
                             .unlimited = practice.unlimited,
                             .invulnerable = practice.invulnerable
    };
    instant = (instant + 1) % 3;
    mission = start_practice(resources, catalog, game, random, options);
    campaign_mode = false;
    launch();
    break;
  }
  case 4:
    campaign_mode = true;
    change_page(shell_page::registration);
    break;
  case 5:
    restore_current();
    end_of_game = game.state != 2;
    if(!end_of_game) {
      change_page(shell_page::mission);
    }
    break;
  case 6:
    save_return = shell_page::main;
    selected_slot = -1;
    change_page(shell_page::saves);
    break;
  case 7:
    practice.mission = 0;
    practice.chassis = 0;
    change_page(shell_page::practice);
    break;
  case 10:
    prior_preferences = preferences;
    change_page(shell_page::preferences);
    break;
  case 11:
    pending = shell_action::demo;
    break;
  case 13:
    pending = shell_action::credits;
    break;
  case 14:
    pending = shell_action::quit;
    break;
  case 15:
    pending = shell_action::manual;
    break;
  case 400:
    if(campaign_mode) {
      save_current();
    }
    change_page(shell_page::main);
    break;
  case 401:
    save_return = page;
    selected_slot = -1;
    change_page(shell_page::saves);
    break;
  case 407:
    campaign_map = false;
    mission_text_view = 1;
    mission_text_page = 0;
    break;
  case 420:
  case 421:
  case 422:
    mission_text_view = id - 419;
    mission_text_page = 0;
    break;
  case 423:
    launch();
    break;
  case 424:
    mission_text_page = std::max(0, mission_text_page - 1);
    break;
  case 425:
    ++mission_text_page;
    break;
  }
}
} // namespace earthsiege2

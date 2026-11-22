#pragma once
#include <filesystem>
#include <map>
#include "campaign/crew.h"
#include "campaign/debrief.h"
#include "campaign/practice.h"
#include "shell/chrome.h"
#include "shell/hangar_art.h"
#include "shell/mission_map.h"
#include "shell/presentation.h"
namespace earthsiege2 {
enum class shell_page {
  main,
  registration,
  practice,
  preferences,
  mission,
  saves,
  weapons,
  repair,
  build,
  armory,
  crew,
  replay
};
enum class shell_action {
  none,
  quit,
  mission,
  demo,
  credits,
  manual
};
class shell_frontend {
  resource_store const &resources;
  campaign_catalog catalog;
  campaign_economy economy;
  hangar_art pictures;
  random_state random;
  std::filesystem::path directory;
  font face;
  font tab_face;
  std::vector<std::string> strings;
  std::map<std::string, std::vector<bitmap>> images;
  palette current_palette;
  shell_page page{shell_page::main};
  shell_action pending{};
  std::vector<shell_movie> movies;
  std::vector<bool> sounds;
  bool briefing_seen{false};
  bool mission_inactive{false};
  void queue_briefing();
  struct hit {
    int id;
    rectangle rect;
    bool press_action{false};
  };
  std::vector<hit> hits;
  int pressed{-1};
  bool name_focus{false};
  bool name_changed{false};
  std::string pilot_name;
  int16_t skill{0};
  int16_t instant{0};
  practice_options practice;
  std::array<uint8_t, 54> preferences{};
  std::array<uint8_t, 54> prior_preferences{};
  saved_game game;
  std::optional<mission_compilation> mission;
  std::optional<squad_data> last_handoff;
  std::optional<shell_mission_map> map;
  std::array<int16_t, 1000> simulator_flags{};
  std::array<std::string, 10> report_figures;
  std::string debrief_text;
  bool end_of_game{false};
  void paint_report(shell_painter &ui);
  void paint_replay(shell_painter &ui);
  void paint_end_of_game(shell_painter &ui);
  bool campaign_mode{true};
  bool have_autosave{false};
  int mission_text_view{1};
  int mission_text_page{0};
  bool campaign_map{true};
  bool renaming{false};
  bool save_focus{false};
  shell_page save_return{shell_page::main};
  int selected_slot{-1};
  std::string save_name;
  std::array<std::string, 12> slot_labels;
  std::array<std::optional<saved_game>, 10> slot_games;
  int launch_refusal{-1};
  void launch();
  void paint_launch_refusal(shell_painter &ui);
  int selected_bay{-1};
  int hardpoint{-1};
  int weapon_row{0};
  int guidance_picture{-1};
  int guidance_kind{-1};
  int crew_row{0};
  int crew_portrait{-1};
  int build_type{0};
  int armory_row{0};
  int scrap_dialog{0};
  int repair_category{0};
  int repair_index{0};
  bool repair_flyer_names{false};
  bool repair_internals{false};
  int repair_mode_caption{0x41};
  int32_t repair_snapshot_salvage{0};
  std::array<int16_t, 33> repair_snapshot{};
  std::vector<std::string> weapon_descriptions;
  std::vector<std::string> weapon_information;
  std::vector<std::string> weapon_names;
  void paint_tabs(framebuffer &frame, int selected);
  void visit_tab(int selected);
  void select_bay(int bay, bool assign = false);
  auto selected_machine()->hangar_machine *;
  auto can_scrap() const->bool;
  auto weapon_id() const->int;
  void select_hardpoint(int slot);
  void snapshot_repairs();
  void paint_squad(framebuffer &frame, shell_painter &ui);
  void paint_weapons(framebuffer &frame, shell_painter &ui);
  void paint_repair(framebuffer &frame, shell_painter &ui);
  void paint_build(framebuffer &frame, shell_painter &ui);
  void paint_armory(framebuffer &frame, shell_painter &ui);
  void paint_crew(framebuffer &frame, shell_painter &ui);
  void paint_scrap(shell_painter &ui);
  void fire_hangar(int id, bool right);
  void paint_saves(shell_painter &ui, uint32_t ticks);
  void save_slot(int index);
  void restore_slot(int index);
  void write_slot_index();
  void change_page(shell_page value);
  auto caption(size_t id) const->std::string const &;
  auto art(std::string const &name)->std::vector<bitmap> const &;
  auto hit_at(int x, int y) const->int;
  void fire(int id, bool right);
  void control(shell_painter &ui, rectangle r, int id, std::string_view label, bool enabled = true,
               uint8_t border = 0x22, uint8_t colour = 0x29);
  void readout(shell_painter &ui, rectangle r, std::string_view value);
  void heading(shell_painter &ui, rectangle r, size_t title, int first, int last, uint8_t border = 0x15);
  void paint_main(shell_painter &ui);
  void paint_registration(shell_painter &ui, uint32_t ticks);
  void paint_practice(shell_painter &ui);
  void paint_preferences(framebuffer &frame, shell_painter &ui);
  void paint_mission(framebuffer &frame, shell_painter &ui);
  void save_preferences();
  void save_current();
  void restore_current();

public:
  shell_frontend(resource_store const &resources, std::filesystem::path directory, int16_t seed = 0);
  void paint(framebuffer &frame, uint32_t ticks = 0);
  void move(int x, int y);
  void mouse(int x, int y, bool down, bool right = false);
  void type(std::string_view text);
  void erase();
  void enter();
  void persist();
  void reload_options();
  auto start_music()->int;
  auto options() const->std::array<uint8_t, 54> const &;
  auto take_movies()->std::vector<shell_movie>;
  auto take_sounds()->std::vector<bool>;                                       // true: tab switch, false: button press
  void finish_campaign_map();
  void finish_mission(mission_results const &result, std::span<int16_t const, 1000> flags,
                      bool debrief = true);
  auto mission_flags() const->std::array<int16_t, 1000> const &;
  auto take_action()->shell_action;
  auto colours() const->palette const &;
  auto current_page() const->shell_page;
  auto current_game() const->saved_game const &;
  auto current_mission() const->mission_compilation const &;
};
} // namespace earthsiege2

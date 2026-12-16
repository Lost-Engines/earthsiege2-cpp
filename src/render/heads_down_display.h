#pragma once
#include "render/damage_detail.h"
#include "render/heads_down_state.h"
#include "render/navigation_map.h"
#include "render/squad_communications.h"
#include "resources/paper_doll.h"
#include "simulation/mission_runtime.h"
namespace earthsiege2 {
class heads_down_display {
  struct pick {
    vec3<int32_t> point{};
    int unit{-1};
    bool held{false};
  };
  struct marker {
    int actor{-1};
    int frame{0};
    int extent{0};
    int nominal{0};
    int colour{0};
    bool ranged{false};
    vec2<int32_t> last{};
    int half{0};
    bool placed{false};
  };
  resource_store const &resources;
  mission_scene const &scene;
  mission_runtime &world;
  squad_communications &radio;
  cockpit_layout const &layout;
  size_t player;
  rectangle screen;
  rectangle column;
  rectangle damage_column;
  rectangle map_area;
  std::array<rectangle, 15> buttons;
  std::array<font, 13> faces;
  std::array<uint8_t, 27> logical;
  std::vector<std::vector<attributed_string>> strings;
  std::vector<bitmap> plates;
  std::vector<bitmap> icons;
  damage_detail damage;
  std::array<int, 5> subjects{};
  std::array<std::string, 5> names;
  std::array<pick, 3> current_picks;
  std::array<pick, 3> saved_picks;
  std::vector<marker> markers;
  std::vector<vec3<int32_t>> route;
  bitmap terrain_map;
  heads_down_map_state map;
  int page_{0};
  int category_{0};
  int subject_{0};
  int selected_pilot{-1};
  int selected_order{-1};
  int chosen_unit{-1};
  int pressed{-1};
  int pending_button{-1};
  int pending_acknowledgement{-1};
  std::array<uint32_t, 15> flash_deadlines{};
  std::array<bool, 15> flash_active{};
  std::array<bool, 15> flash_painted{};
  int warning_prompt{-1};
  int warning_periods{0};
  bool prompt_visible{false};
  std::array<int, 3> indicator_colours{-1, -1, -1};
  std::array<int, 8> order_outlines{-1, -1, -1, -1, -1, -1, -1, -1};
  int previous_order{-1};
  bool orders_repaint{false};
  void key_button(int widget, uint32_t now);
  bool dark{false};
  bool ready{false};
  bool blink{true};
  uint32_t next_blink{31};
  int page_repaint{2};
  bool map_dirty{true};
  bool map_cached{false};
  framebuffer saved_map;
  auto text(int group, int entry = 0) const->std::string const &;
  void select_pilot(int slot);
  void select_order(int verb);
  void transmit();
  void cancel();
  void select_subject(int step);
  void pick_at(vec2<int32_t> p);
  auto unit_at(vec2<int32_t> p) const->int;
  void cycle_unit();
  void map_page(framebuffer &frame, uint32_t now, std::optional<vec3<int32_t>> nav);
  void damage_page(framebuffer &frame);
  void comm_boxes(framebuffer &frame);
  void draw_marker(framebuffer &frame, marker &mark, bool selected);

public:
  heads_down_display(resource_store const &resources, mission_script const &script,
                     mission_scene const &scene, mission_runtime &world, squad_communications &radio,
                     cockpit_layout const &layout);
  auto page() const->int {
    return page_;
  }
  auto category() const->int {
    return category_;
  }
  auto pilot() const->int {
    return selected_pilot;
  }
  auto order() const->int {
    return selected_order;
  }
  auto view_state() const->heads_down_map_state const & {
    return map;
  }
  void sensor_state(bool value);
  void post_acknowledgement(uint32_t now);
  void set_page(int page);
  void activate(int widget);
  auto hit(vec2<int32_t> point) const->int;
  void press(int widget) {
    pressed = widget;
  }
  void click(vec2<int32_t> point, bool twice = false);
  // Original PC set-1 scancodes, independent of the window library.
  auto key(int scancode, vec2<int32_t> pointer, uint32_t now = 0)->bool;
  void draw(framebuffer &frame, uint32_t now, std::optional<vec3<int32_t>> nav = {});
};
} // namespace earthsiege2

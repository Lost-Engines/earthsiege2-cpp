#pragma once
#include <map>
#include <optional>
#include "render/cockpit_instruments.h"
#include "render/flash_comm.h"
#include "render/mfd_status.h"
#include "render/missile_camera.h"
#include "render/navigation_map.h"
namespace earthsiege2 {
class mfd_display {
  struct diagram_asset {
    paper_doll diagram;
    std::vector<bitmap> images;
  };
  struct identity {
    std::string stem;
    std::string name;
    std::string pilot;
    bool squadmate{false};
  };
  resource_store const &resources;
  std::vector<structure_type> structures;
  std::vector<identity> identities;
  std::map<std::string, diagram_asset, std::less<>> diagrams;
  std::array<std::vector<bitmap>, 4> silhouettes;
  std::array<font, 4> fonts;
  std::array<uint8_t, 27> logical;
  std::vector<std::vector<attributed_string>> strings;
  std::vector<size_t> roster;
  size_t roster_cursor{0};
  size_t player;
  rectangle map_bounds;
  bitmap terrain_map;
  std::vector<bitmap> comm_plates;
  font comm_yellow;
  font comm_off;
  mfd_mode selection;
  missile_camera_state missile_state;
  framebuffer missile_frame{195, 121};
  font missile_red;
  bool changed{true};
  uint32_t refresh{0};
  std::array<status_latch, 2> latches;
  std::array<status_page, 2> pages;
  std::array<std::string, 2> painted_stems;
  auto read_subject(int id, mission_scene const &scene, mission_combat const &combat) const->status_subject;
  auto diagram(std::string const &stem)->diagram_asset const &;

public:
  std::optional<int> target_component;
  flash_comm comm;
  missile_camera_input missile;
  std::function<void(framebuffer &, missile_camera_picture const &)> render_missile;
  void synchronize(bool eo) {
    changed = selection.synchronize(eo) || changed;
  }
  auto holds_missile() const->bool {
    return selection.holding != -1;
  }
  mfd_display(resource_store const &resources, mission_script const &script, mission_scene const &scene,
              std::span<squad_member const> squad, size_t player);
  auto mode() const->int {
    return selection.selected;
  }
  void set_mode(int value);
  void select();
  void draw(framebuffer &frame, cockpit_layout const &layout, mission_scene const &scene,
            mission_combat const &combat, cockpit_instruments const &instruments, int16_t twist, uint32_t now,
            int pressed = -1, std::optional<vec2<int32_t>> eye = std::nullopt);
};
} // namespace earthsiege2

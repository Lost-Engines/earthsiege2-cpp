#pragma once
#include "render/cockpit_instruments.h"
#include "render/flash_comm.h"
#include "render/mfd_status.h"
#include "render/navigation_map.h"
#include <map>
namespace earthsiege2 {
class mfd_display {
  struct diagram_asset {
    paper_doll diagram;
    std::vector<bitmap> images;
  };
  struct identity {
    std::string stem, name, pilot;
    bool squadmate{};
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
  size_t roster_cursor{}, player;
  rectangle map_bounds;
  bitmap terrain_map;
  std::vector<bitmap> comm_plates;
  font comm_yellow, comm_off;
  int selected_mode{3};
  bool changed{true};
  uint32_t refresh{};
  std::array<status_latch, 2> latches;
  std::array<status_page, 2> pages;
  std::array<std::string, 2> painted_stems;
  auto read_subject(int id, mission_scene const &scene, mission_combat const &combat) const -> status_subject;
  auto diagram(std::string const &stem) -> diagram_asset const &;

public:
  flash_comm comm;
  mfd_display(resource_store const &resources, mission_script const &script, mission_scene const &scene,
              std::span<squad_member const> squad, size_t player);
  auto mode() const -> int {
    return selected_mode;
  }
  void set_mode(int value);
  void select();
  void draw(framebuffer &frame, cockpit_layout const &layout, mission_scene const &scene,
            mission_combat const &combat, cockpit_instruments const &instruments, int16_t twist, uint32_t now,
            int pressed = -1);
};
} // namespace earthsiege2

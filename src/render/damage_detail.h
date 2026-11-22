#pragma once
#include <map>
#include "render/framebuffer.h"
#include "resources/paper_doll.h"
#include "resources/resource_store.h"
#include "resources/strings.h"
namespace earthsiege2 {
struct damage_detail_weapon {
  uint8_t slot{0};
  int icon{-1};
  std::string name;
};
struct damage_detail_subject {
  std::string stem;
  bool flyer{false};
  std::array<int16_t, 42> readings{};
  std::vector<damage_detail_weapon> mounts;
};
class damage_detail {
  struct diagram_asset {
    paper_doll layout;
    std::vector<bitmap> images;
  };
  resource_store const &resources;
  std::array<font, 13> faces;
  std::array<uint8_t, 27> logical;
  std::vector<std::vector<attributed_string>> strings;
  std::vector<bitmap> weapon_icons;
  std::vector<vec2<int32_t>> weapon_sizes;
  std::map<std::string, diagram_asset, std::less<>> diagrams;
  auto diagram(std::string const &stem)->diagram_asset const &;
  auto text(int group, int item = 0) const->std::string const &;

public:
  explicit damage_detail(resource_store const &resources);
  void draw(framebuffer &frame, rectangle screen, rectangle column, int category,
            damage_detail_subject const *subject, int subject_slot, std::string const &caption,
            bool target_selected = false);
};
} // namespace earthsiege2

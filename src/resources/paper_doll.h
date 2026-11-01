#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct diagram_region {
  int32_t index{}, left{}, top{}, right{}, bottom{}, colour{}, mode{};
};
struct diagram_view {
  vec2<int32_t> origin{}, size{};
  std::vector<diagram_region> regions;
};
struct diagram_mount {
  int32_t x{}, y{}, frame_offset{}, alignment{}, flags{};
};
struct paper_doll {
  std::vector<diagram_view> views;
  std::vector<diagram_mount> mounts;
};
// PDG coordinates are authored for 320-wide screens. Keep them unscaled here.
auto read_paper_doll(bytes source) -> paper_doll;
} // namespace earthsiege2

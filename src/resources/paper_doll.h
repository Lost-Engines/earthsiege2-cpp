#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct diagram_region {
  int32_t index{0};
  int32_t left{0};
  int32_t top{0};
  int32_t right{0};
  int32_t bottom{0};
  int32_t colour{0};
  int32_t mode{0};
};
struct diagram_view {
  vec2<int32_t> origin{};
  vec2<int32_t> size{};
  std::vector<diagram_region> regions;
};
struct diagram_mount {
  int32_t x{0};
  int32_t y{0};
  int32_t frame_offset{0};
  int32_t alignment{0};
  int32_t flags{0};
};
struct paper_doll {
  std::vector<diagram_view> views;
  std::vector<diagram_mount> mounts;
};
// PDG coordinates are authored for 320-wide screens. Keep them unscaled here.
auto read_paper_doll(bytes source)->paper_doll;
} // namespace earthsiege2

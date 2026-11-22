#pragma once
#include <string_view>
#include "render/framebuffer.h"
namespace earthsiege2 {
struct shell_movie {
  int id{0};
  rectangle area{32, 60, 607, 419};
  bool location{false};
};
auto movie_name(int id)->std::string_view;
} // namespace earthsiege2

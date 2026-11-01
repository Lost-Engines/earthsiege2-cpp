#pragma once
#include "render/framebuffer.h"
#include <string_view>
namespace earthsiege2 {
struct shell_movie {
  int id{};
  rectangle area{32, 60, 607, 419};
  bool location{};
};
auto movie_name(int id) -> std::string_view;
} // namespace earthsiege2

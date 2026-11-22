#pragma once
#include "resources/resource_store.h"
namespace earthsiege2 {
struct shell_run_options {
  std::filesystem::path data;
  std::filesystem::path saves;
  std::filesystem::path manual;
  std::filesystem::path screenshot;
  unsigned scale{0};
  unsigned frames{0};
  bool skip_intro{false};
  bool no_movies{false};
  bool no_audio{false};
  bool developer{false};
};
void run_shell(resource_store const &resources, shell_run_options options);
} // namespace earthsiege2

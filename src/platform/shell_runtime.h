#pragma once
#include "resources/resource_store.h"
namespace earthsiege2 {
struct shell_run_options {
  std::filesystem::path data, saves, manual, screenshot;
  unsigned scale{}, frames{};
  bool skip_intro{}, no_movies{}, no_audio{}, developer{};
};
void run_shell(resource_store const &resources, shell_run_options options);
} // namespace earthsiege2

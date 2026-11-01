#pragma once
#include "resources/herc.h"
namespace earthsiege2 {
struct collision_node {
  int16_t part{};
  std::vector<collision_cluster> clusters;
};
auto read_collision_model(bytes data) -> std::vector<collision_node>;
auto read_collision_library(bytes data) -> std::vector<std::vector<collision_node>>;
} // namespace earthsiege2

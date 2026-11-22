#pragma once
#include "resources/herc.h"
#include "simulation/model_instance.h"
namespace earthsiege2 {
// The renderer and simulation share one pose. The owning model must outlive it.
struct component_anchor {
  int16_t part{-1};
  vec3<int16_t> centre{};
};
struct model_rig {
  model_part const *root{nullptr};
  model_instance *pose{nullptr};
  chassis_profile const *profile{nullptr};
};
} // namespace earthsiege2

#pragma once
#include "platform/window.h"
#include "simulation/mission_scene.h"

namespace earthsiege2 {

void preview_mission(resource_store const &resources, mission_script const &script, std::span<squad_member const> squad,
                     unsigned int scale, unsigned int frames, std::filesystem::path const &screenshot);

} // namespace earthsiege2

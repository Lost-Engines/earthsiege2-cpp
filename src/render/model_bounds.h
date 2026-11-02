#pragma once
#include "render/projection.h"
#include "render/framebuffer.h"
namespace earthsiege2 {
// Original TSBounds_ScreenVisibility: 0 outside, 1 clipped, 2 fully inside.
auto model_visibility(vec3<int32_t> centre, int16_t radius,
                      camera_projection const &projection, rectangle const &bounds) -> int;
}

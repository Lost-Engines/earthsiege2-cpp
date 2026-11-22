#pragma once
#include "render/framebuffer.h"
#include "render/projection.h"
namespace earthsiege2 {
// Original TSBounds_ScreenVisibility: 0 outside, 1 clipped, 2 fully inside.
auto model_visibility(vec3<int32_t> centre, int16_t radius,
                      camera_projection const &projection, rectangle const &bounds)->int;
}

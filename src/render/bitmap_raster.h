#pragma once
#include "render/framebuffer.h"
#include "resources/model.h"

namespace earthsiege2 {

void draw_bitmap_polygon(framebuffer &target, std::span<vec2<int32_t> const> points,
                         std::span<vec2<int32_t> const> coordinates, bitmap const &source,
                         rectangle bounds, bytes translation = {});

} // namespace earthsiege2

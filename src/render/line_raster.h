#pragma once
#include "render/framebuffer.h"
#include "resources/model.h"

namespace earthsiege2 {

auto clip_line_rectangle(vec2<int32_t> &first, vec2<int32_t> &second, rectangle bounds)->bool;
void draw_line(framebuffer &target, vec2<int32_t> first, vec2<int32_t> second, rectangle bounds, uint8_t colour);

} // namespace earthsiege2

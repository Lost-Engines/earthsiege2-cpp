#pragma once
#include "render/framebuffer.h"
#include "resources/model.h"
namespace earthsiege2 {
void draw_ellipse(framebuffer &frame, vec2<int> centre, int half_width, int half_height, uint8_t colour,
                  bool filled = false);
void draw_rotated_bitmap(framebuffer &frame, bitmap const &image, vec2<int> corner, int16_t angle);
void draw_rotated_bitmap(framebuffer &frame, bitmap const &image, vec2<int> corner, int16_t angle,
                         vec2<int> extent);
} // namespace earthsiege2

#pragma once
#include "render/model_renderer.h"
#include "simulation/beams.h"
namespace earthsiege2 {
auto beam_ribbon(vec3<int32_t> start, vec3<int32_t> end, int16_t half_width,
                 camera_projection const &projection, texture_descriptor const &frame)
    -> std::vector<texture_vertex>;
void draw_beam(framebuffer &target, beam_tracer const &beam, beam_type const &type, model_view const &view,
               texture_atlas const &atlas, std::span<texture_descriptor const> frames,
               texture_workspace &workspace);
} // namespace earthsiege2

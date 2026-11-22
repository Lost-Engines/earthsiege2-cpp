#include <algorithm>
#include <cstdlib>
#include <iostream>
#include "render/beam_renderer.h"
using earthsiege2::beam_ribbon;
using earthsiege2::beam_tracer;
using earthsiege2::binary_reader;
using earthsiege2::bitmap;
using earthsiege2::camera_projection;
using earthsiege2::draw_beam;
using earthsiege2::framebuffer;
using earthsiege2::model_view;
using earthsiege2::read_file;
using earthsiege2::rotation_transform;
using earthsiege2::texture_atlas;
using earthsiege2::texture_workspace;
using earthsiege2::vec3;
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected native ribbon fixture"};
    }
    auto data = read_file(argv[1]);
    binary_reader f{data};
    f.take(8);
    auto count = f.integer<uint32_t>();
    size_t drawn{0};
    for(size_t i{0}; i < count; ++i) {
      vec3<int32_t> a;
      vec3<int32_t> b;
      for(auto &v : a) {
        v = f.integer<int32_t>();
      }
      for(auto &v : b) {
        v = f.integer<int32_t>();
      }
      auto width = f.integer<int32_t>();
      camera_projection p;
      p.perspective_shift = f.integer<int32_t>();
      p.near_distance = f.integer<int32_t>();
      p.orthographic_divisor = f.integer<int32_t>();
      for(auto &v : p.centre) {
        v = f.integer<int32_t>();
      }
      bool visible = f.integer<uint8_t>();
      std::vector<std::array<int32_t, 4>> expected;
      if(visible) {
        for(int n{0}; n < 4; ++n) {
          std::array<int32_t, 4> v;
          for(auto &x : v) {
            x = f.integer<int32_t>();
          }
          expected.push_back(v);
        }
      }
      auto actual = beam_ribbon(a, b, int16_t(width), p, {13, 37, 25, 68, 0, false});
      if(actual.size() != expected.size()) {
        throw std::runtime_error{"visibility case " + std::to_string(i)};
      }
      for(size_t k{0}; k < actual.size(); ++k) {
        auto const &v{actual[k]};
        std::array<int32_t, 4> got{v[0], v[1], v[3], v[4]};
        if(got != expected[k]) {
          std::cerr << "case " << i << " corner " << k << " got ";
          for(auto x : got) {
            std::cerr << x << ' ';
          }
          std::cerr << " wanted ";
          for(auto x : expected[k]) {
            std::cerr << x << ' ';
          }
          throw std::runtime_error{"ribbon mismatch"};
        }
      }
      drawn += visible;
    }
    f.require_end();
    // Fullbright lasers have no translation table. Exercise the complete draw,
    // rather than just its projected corners (the recorded demos exposed this).
    bitmap image;
    image.width = image.height = 16;
    image.pixels.assign(256, 73);
    texture_atlas atlas;
    auto frames = atlas.add(std::span{&image, 1});
    beam_tracer beam;
    beam.points = {{-100, 1024, 0}, {100, 1024, 0}};
    model_view view;
    view.camera = rotation_transform({});
    view.projection = {9, 256, 256, {320, 240}};
    view.bounds = {0, 0, 639, 479};
    framebuffer canvas;
    canvas.clear(0);
    texture_workspace workspace;
    draw_beam(canvas, beam, {20, 0, 0}, view, atlas, frames, workspace);
    if(canvas.pixels()[240 * 640 + 320] != 73 || std::ranges::count(canvas.pixels(), uint8_t{73}) < 100) {
      throw std::runtime_error{"fullbright laser raster"};
    }

    std::cout << count << " original beam ribbons; " << drawn << " visible\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

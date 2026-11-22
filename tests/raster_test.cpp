#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "render/gouraud_raster.h"
#include "render/line_raster.h"
#include "render/polygon_raster.h"
#include "render/texture_raster.h"

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::crc32;
  using earthsiege2::draw_gouraud_triangle;
  using earthsiege2::draw_line;
  using earthsiege2::draw_linear_texture;
  using earthsiege2::draw_perspective_texture;
  using earthsiege2::draw_solid_polygon;
  using earthsiege2::framebuffer;
  using earthsiege2::polygon_winding;
  using earthsiege2::project_texture;
  using earthsiege2::read_file;
  using earthsiege2::rectangle;
  using earthsiege2::texture_style;
  using earthsiege2::texture_vertex;
  using earthsiege2::texture_view;
  using earthsiege2::texture_workspace;
  using earthsiege2::vec2;
  using earthsiege2::vec3;
  try {
    if(argc != 2) throw std::runtime_error{"expected raster fixtures"};
    auto const data{read_file(argv[1])};
    binary_reader file{data};
    auto const integer{[&]{return file.integer<int32_t>();}};
    auto const count{file.integer<uint32_t>()};
    std::vector<uint8_t> page(65536);
    std::vector<uint8_t> remap(8192);
    for(int y{0}; y < 256; ++y) {
      for(int x{0}; x < 256; ++x) page[y * 256 + x] = (x + y) % 5 ? (x * 7 + y * 11) & 255 : 0;
    }
    for(int row{0}; row < 32; ++row) {
      for(int v{0}; v < 256; ++v) remap[row * 256 + v] = (v + row * 7) & 255;
    }
    texture_workspace workspace;
    int previous_width{0};
    int previous_kind{-1};
    for(unsigned int i{0}; i < count; ++i) {
      int const kind{integer()};
      int const width{integer()};
      int const height{integer()};
      rectangle const bounds{integer(), integer(), integer(), integer()};
      int const vertices{integer()};
      framebuffer target{width, height};
      target.clear(kind < 2 ? 0 : 123);
      if(previous_kind != kind || previous_width != width) workspace.rows.clear();
      previous_kind = kind;
      previous_width = width;
      if(kind < 3) {
        std::vector<vec2<int32_t>> points;
        for(int j{0}; j < vertices; ++j) points.push_back({integer(), integer()});
        if(kind == 2) {
          std::array<uint8_t, 3> const shades{static_cast<uint8_t>(integer()), static_cast<uint8_t>(integer()), static_cast<uint8_t>(integer())};
          draw_gouraud_triangle(target, {points.at(0), points.at(1), points.at(2)}, shades, bounds);
        } else {
          auto const colour{static_cast<uint8_t>(integer())};
          if(kind == 0) {
            draw_solid_polygon(target, points, bounds, colour, polygon_winding::detect);
          } else {
            draw_line(target, points.at(0), points.at(1), bounds, colour);
          }
        }
      } else if(kind == 3) {
        std::vector<texture_vertex> points(static_cast<size_t>(vertices));
        for(auto &p : points) {
          for(auto &v : p) v = integer();
        }
        texture_style const style{
          .mode{integer()},
          .shade{static_cast<uint8_t>(integer())},
          .transparent{integer() != 0}
        };
        draw_linear_texture(target, points, page, remap, bounds, style, workspace);
      } else {
        std::vector<vec3<int32_t>> points;
        std::vector<vec2<int32_t>> uv;
        std::vector<uint8_t> shades;
        for(int j{0}; j < vertices; ++j) {
          points.push_back({integer(), integer(), integer()});
          uv.push_back({integer(), integer()});
          shades.push_back(static_cast<uint8_t>(integer()));
        }
        texture_view const view{static_cast<unsigned int>(integer()), integer(), {width / 2, height / 2}, bounds};
        texture_style style{
          .mode{integer()},
          .shade{shades.front()}
        };
        style.quadratic = integer() != 0;
        style.transparent = integer() != 0;
        auto const projected{project_texture(points, uv, shades, view, style.mode, true)};
        draw_perspective_texture(target, projected, page, remap, bounds, style, workspace);
      }
      auto const expected{file.integer<uint32_t>()};
      auto const actual{crc32(target.pixels())};
      if(actual != expected) throw std::runtime_error{"raster case " + std::to_string(i) + " kind " + std::to_string(kind) + ": expected " + std::to_string(expected) + " got " + std::to_string(actual)};
    }
    file.require_end();
    std::cout << count << " original indexed raster frames match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

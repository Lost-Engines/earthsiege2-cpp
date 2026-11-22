#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "render/environment.h"
#include "render/terrain_renderer.h"
#include "resources/resource_store.h"

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::crc32;
  using earthsiege2::draw_sky;
  using earthsiege2::framebuffer;
  using earthsiege2::read_bitmaps;
  using earthsiege2::read_file;
  using earthsiege2::read_material_table;
  using earthsiege2::read_palette;
  using earthsiege2::read_world_settings;
  using earthsiege2::resource_store;
  using earthsiege2::sky_view;
  using earthsiege2::terrain_cell;
  using earthsiege2::terrain_command;
  using earthsiege2::terrain_commands;
  using earthsiege2::terrain_region;
  using earthsiege2::terrain_renderer;
  using earthsiege2::terrain_surface;
  using earthsiege2::terrain_view;
  try {
    if(argc != 3) throw std::runtime_error{"expected resources and ground fixtures"};
    resource_store resources{argv[1]};
    auto const data{read_file(argv[2])};
    binary_reader file{data};
    auto const grids{file.integer<uint32_t>()};
    std::vector<std::vector<terrain_cell>> storage(grids);
    std::vector<terrain_surface> ground(grids);
    for(unsigned int i{0}; i < grids; ++i) {
      auto &g{ground[i]};
      g.columns = file.integer<uint32_t>();
      g.rows = file.integer<uint32_t>();
      g.cell_shift = file.integer<uint32_t>();
      g.height_scale = file.integer<uint32_t>();
      g.highest = 255 * g.height_scale;
      auto &cells{storage[i]};
      cells.resize(g.columns * g.rows);
      for(auto &c : cells) {
        c.height = file.integer<uint8_t>();
        for(auto &v : c.near_normal) v = file.integer<int16_t>();
        for(auto &v : c.far_normal) v = file.integer<int16_t>();
        c.near_shade = file.integer<uint8_t>();
        c.far_shade = file.integer<uint8_t>();
        auto const flags{file.integer<uint8_t>()};
        c.diagonal = flags & 3;
        c.material = flags >> 2;
      }
      g.cells = cells;
    }
    auto const materials{read_material_table(resources.read("dat/mat0.dat"))};
    terrain_region region;
    terrain_renderer renderer;
    auto const count{file.integer<uint32_t>()};
    size_t command_total{0};
    for(unsigned int i{0}; i < count; ++i) {
      auto const reset{file.integer<int32_t>()};
      auto const grid{file.integer<int32_t>()};
      auto const world{file.integer<int32_t>()};
      auto const width{file.integer<int32_t>()};
      auto const height{file.integer<int32_t>()};
      terrain_view view;
      view.detail = file.integer<int32_t>();
      for(auto &v : view.position) v = file.integer<int32_t>();
      for(auto &v : view.angles) v = file.integer<int32_t>();
      view.projection.perspective_shift = width == 640 ? 9 : 8;
      view.projection.centre = {width / 2, height / 2};
      view.bounds = {0, 0, width - 1, height - 1};
      auto const checksum{file.integer<uint32_t>()};
      auto const commands{file.integer<uint32_t>()};
      std::vector<terrain_command> expected(commands);
      for(auto &c : expected) {
        for(auto &v : c.cell) v = file.integer<int32_t>();
        c.texture = file.integer<int32_t>();
        c.fog_bias = file.integer<int32_t>();
        c.shade = file.integer<int32_t>();
        c.perspective = file.integer<int32_t>();
        c.quadratic = file.integer<int32_t>();
        auto const size{file.integer<int32_t>()};
        file.integer<int32_t>();
        c.points.resize(size);
        c.uv.resize(size);
        for(int j{0}; j < size; ++j) {
          for(auto &v : c.points[j]) v = file.integer<int32_t>();
          for(auto &v : c.uv[j]) v = file.integer<int32_t>();
        }
      }
      if(reset) {
        region = {};
        renderer = {};
      }
      auto const &g{ground.at(grid)};
      region.update(g.columns, g.rows, g.cell_shift, g.highest, view.position, view.angles, view.projection, view.bounds, view.detail);
      auto const prefix{std::string{"world"} + std::to_string(world)};
      auto const w{read_world_settings(resources.read("wld/" + prefix + ".wld"))};
      auto const ramp{resources.read("rmp/" + prefix + ".rmp")};
      binary_reader ramp_header{ramp};
      auto const levels{ramp_header.integer<uint32_t>()};
      auto const slices{ramp_header.integer<uint32_t>()};
      auto const actual{terrain_commands(g, view, region, materials.materials, levels, slices)};
      if(actual != expected) {
        std::cerr << "frame " << i << ": " << actual.size() << " vs " << expected.size() << " commands\n";
        for(size_t j{0}; j < std::min(actual.size(), expected.size()); ++j) {
          if(actual[j] != expected[j]) {
            for(auto const &c : {actual[j], expected[j]}) {
              std::cerr << "command " << j << " cell " << c.cell[0] << ',' << c.cell[1] << " page " << c.texture << " bias " << c.fog_bias << " shade " << int(c.shade) << " near " << c.perspective << " quadratic " << c.quadratic << '\n';
              for(size_t k{0}; k < c.points.size(); ++k) std::cerr << c.points[k][0] << ',' << c.points[k][1] << ',' << c.points[k][2] << " uv " << c.uv[k][0] << ',' << c.uv[k][1] << '\n';
            }
            break;
          }
        }
        throw std::runtime_error{"ground draw commands differ"};
      }
      framebuffer target{width, height};
      sky_view sky;
      sky.scale = width == 640;
      sky.projection_shift = view.projection.perspective_shift;
      sky.pitch = view.angles[0];
      sky.roll = view.angles[1];
      sky.centre = view.projection.centre;
      sky.bounds = view.bounds;
      draw_sky(target, w, sky);
      auto const pages{read_bitmaps(resources.read("dba/" + w.names[3] + ".dba"))};
      renderer.draw(target, actual, view, pages, ramp.subspan(8));
      if(crc32(target.pixels()) != checksum) {
        target.save("ground-failed.ppm", read_palette(resources.read("dpl/" + prefix + ".dpl")));
        std::ofstream raw{"ground-failed.raw", std::ios::binary};
        raw.write(reinterpret_cast<char const *>(target.pixels().data()), target.pixels().size());
        throw std::runtime_error{"ground frame " + std::to_string(i) + " differs"};
      }
      command_total += commands;
    }
    file.require_end();
    std::cout << count << " complete original terrain frames and " << command_total << " draw commands match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

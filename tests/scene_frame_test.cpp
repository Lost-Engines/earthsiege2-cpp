#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "render/scene_renderer.h"

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::crc32;
  using earthsiege2::framebuffer;
  using earthsiege2::read_file;
  using earthsiege2::read_mission_script;
  using earthsiege2::read_squad;
  using earthsiege2::resource_store;
  using earthsiege2::scene_loader;
  using earthsiege2::scene_renderer;
  using earthsiege2::scene_view;
  using earthsiege2::squad_data;
  try {
    if(argc != 3 && argc != 4) {
      throw std::runtime_error{"expected resources and scene-frame fixtures"};
    }
    resource_store resources{argv[1]};
    scene_loader loader{resources};
    auto const data{read_file(argv[2])};
    binary_reader file{data};
    auto const count{file.integer<uint32_t>()};
    auto const blob{[&]{return file.take(file.integer<uint32_t>());}};
    size_t objects{0};
    size_t polygons{0};
    size_t failures{0};
    for(unsigned int i{0}; i < count; ++i) {
      auto const script{read_mission_script(blob())};
      auto const squad_bytes{blob()};
      auto const squad{squad_bytes.empty() ? squad_data{} : read_squad(squad_bytes)};
      auto const width{file.integer<int32_t>()};
      auto const height{file.integer<int32_t>()};
      scene_view view;
      view.detail = file.integer<int32_t>();
      for(auto &v : view.position) {
        v = file.integer<int32_t>();
      }
      for(auto &v : view.angles) {
        v = file.integer<int32_t>();
      }
      view.projection.perspective_shift = width == 640 ? 9 : 8;
      view.projection.centre = {width / 2, height / 2};
      view.bounds = {0, 0, width - 1, height - 1};
      if(argc == 4) {
        view.projection.perspective_shift = 7;
        view.projection.near_distance = 128;
        view.projection.centre = {(width - 1) / 2, (height - 1) / 2};
        view.sky = view.terrain_textures = false;
      }
      auto const checksum{file.integer<uint32_t>()};
      auto scene{loader.load(script, squad.members)};
      scene_renderer renderer{resources, scene};
      framebuffer frame{width, height};
      if(argc == 4) {
        binary_reader colours{resources.read("dat/colors.dat")};
        colours.seek(32);
        frame.fill({0, 0, width - 2, height - 1}, uint8_t(colours.integer<int16_t>()));
      }
      auto const counts{renderer.draw(frame, scene, view)};
      objects += counts.objects;
      polygons += counts.terrain_polygons;
      if(crc32(frame.pixels()) != checksum) {
        frame.save("scene-" + std::to_string(i) + ".ppm", renderer.colours());
        std::ofstream raw{"scene-" + std::to_string(i) + ".raw", std::ios::binary};
        raw.write(reinterpret_cast<char const *>(frame.pixels().data()), frame.pixels().size());
        std::cerr << "scene " << i << " differs; " << counts.objects << " objects, "
                  << counts.terrain_polygons << " ground polygons\n";
        ++failures;
      }
    }
    file.require_end();
    if(failures) {
      throw std::runtime_error{std::to_string(failures) + " of " + std::to_string(count) +
                               " original assembled frames differ"};
    }
    std::cout << count << " assembled original frames match, with " << objects << " object draws and "
              << polygons << " ground polygons\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

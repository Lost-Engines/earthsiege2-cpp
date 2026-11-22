#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "render/model_renderer.h"
#include "resources/resource_store.h"
#include "simulation/model_math.h"

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::bitmap;
  using earthsiege2::bytes;
  using earthsiege2::crc32;
  using earthsiege2::default_world_light;
  using earthsiege2::framebuffer;
  using earthsiege2::inverse_transform;
  using earthsiege2::light;
  using earthsiege2::model_environment;
  using earthsiege2::model_instance;
  using earthsiege2::model_renderer;
  using earthsiege2::model_textures;
  using earthsiege2::model_transform;
  using earthsiege2::model_view;
  using earthsiege2::read_bitmaps;
  using earthsiege2::read_file;
  using earthsiege2::read_model;
  using earthsiege2::read_palette;
  using earthsiege2::resource_store;
  using earthsiege2::rotation_transform;
  using earthsiege2::shape_part;
  using earthsiege2::texture_atlas;
  using earthsiege2::vec3;
  try {
    if(argc != 3) throw std::runtime_error{"expected resources and model fixtures"};
    resource_store resources{argv[1]};
    auto const data{read_file(argv[2])};
    binary_reader file{data};
    auto const count{file.integer<uint32_t>()};
    auto const text{[&]{
      binary_reader name{file.take(file.integer<uint32_t>())};
      return name.cstring();
    }};
    std::array<light, 1> lights{default_world_light()};
    model_renderer renderer;
    size_t failures{0};
    for(unsigned int i{0}; i < count; ++i) {
      auto const id{text()};
      auto const key{text()};
      auto const bank{text()};
      auto const root{file.integer<int32_t>()};
      auto const world{file.integer<int32_t>()};
      auto const width{file.integer<int32_t>()};
      auto const height{file.integer<int32_t>()};
      auto const shading{file.integer<int32_t>()};
      auto const cell{file.integer<int32_t>()};
      vec3<int32_t> position;
      vec3<int16_t> angles;
      for(auto &v : position) v = file.integer<int32_t>();
      for(auto &v : angles) v = static_cast<int16_t>(file.integer<int32_t>());
      model_transform placement;
      for(auto &v : placement.basis) v = static_cast<int16_t>(file.integer<int32_t>());
      placement.type = static_cast<uint8_t>(file.integer<int32_t>());
      placement.flags = static_cast<uint8_t>(file.integer<int32_t>());
      for(auto &v : placement.translation) v = file.integer<int32_t>();
      auto const expected{file.integer<uint32_t>()};
      auto const model{read_model(resources.read(key))};
      auto const &shape{model.roots.at(root)};
      model_instance instance{std::get<shape_part>(shape.content)};
      if(cell >= 0) instance.cell_frames()[0] = cell;
      auto const colours{read_palette(resources.read("dpl/world" + std::to_string(world) + ".dpl"))};
      auto const remap{resources.read("rmp/world" + std::to_string(world) + ".rmp")};
      auto const images{bank.empty() ? std::vector<bitmap>{} : read_bitmaps(resources.read(bank))};
      texture_atlas atlas;
      auto const descriptors{atlas.add(images)};
      model_textures const textures{&atlas, descriptors, images};
      model_environment const environment{colours, bytes{remap}.subspan(8), lights};
      model_view view;
      auto camera{rotation_transform(angles)};
      camera.translation = position;
      view.camera = inverse_transform(camera);
      view.bounds = {0, 0, width - 1, height - 1};
      view.projection.centre = {width / 2, height / 2};
      view.texture_mode = shading;
      framebuffer target{width, height};
      target.clear(123);
      renderer.draw(target, shape, instance, placement, view, environment, textures);
      auto const actual{crc32(target.pixels())};
      if(actual != expected) {
        if(failures < 20) {
          target.save("model-" + id + ".ppm", colours);
          std::ofstream raw{"model-" + id + ".raw", std::ios::binary};
          raw.write(reinterpret_cast<char const *>(target.pixels().data()), target.pixels().size());
          std::cerr << id << ": pixels differ (" << actual << " vs " << expected << ")\n";
        }
        ++failures;
      }
    }
    file.require_end();
    if(failures) throw std::runtime_error{std::to_string(failures) + " / " + std::to_string(count) + " original model frames differ"};
    std::cout << count << " complete original model frames match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

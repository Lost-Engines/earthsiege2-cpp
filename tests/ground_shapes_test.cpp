#include <algorithm>
#include <cstdlib>
#include <format>
#include <iostream>
#include "render/model_renderer.h"
#include "resources/resource_store.h"
#include "simulation/ground_vehicle.h"
#include "simulation/model_math.h"
using earthsiege2::binary_reader;
using earthsiege2::bytes;
using earthsiege2::conform_to_terrain;
using earthsiege2::default_world_light;
using earthsiege2::framebuffer;
using earthsiege2::inverse_transform;
using earthsiege2::light;
using earthsiege2::model_environment;
using earthsiege2::model_instance;
using earthsiege2::model_renderer;
using earthsiege2::model_view;
using earthsiege2::read_bitmaps;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::read_palette;
using earthsiege2::resource_store;
using earthsiege2::rotation_transform;
using earthsiege2::shape_part;
using earthsiege2::texture_atlas;
using earthsiege2::vec2;
using earthsiege2::vec3;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"expected resources and ground-shape fixtures"};
  }
  resource_store resources{argv[1]};
  auto data = read_file(argv[2]);
  binary_reader file{data, "original ground shapes"};
  auto magic = file.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), magic.size()} != "ES2FLAT1") {
    file.fail("magic");
  }
  auto models = read_model(resources.read("dts/flat2.dts"));
  auto images = read_bitmaps(resources.read("dba/flat2.dba"));
  texture_atlas atlas;
  auto descriptors = atlas.add(images);
  auto point{[&]<class T, size_t N>(std::array<T, N> &value){
    for(auto &v : value) {
      v = file.integer<T>();
    }
  }};
  framebuffer frame{320, 240};
  size_t checked{0};
  auto cases = file.integer<uint16_t>();
  for(unsigned test{0}; test < cases; ++test) {
    auto root = file.integer<uint8_t>();
    auto world = file.integer<uint8_t>();
    auto const &part{models.roots.at(root)};
    auto colours = read_palette(resources.read("dpl/world" + std::to_string(world) + ".dpl"));
    auto remap = resources.read("rmp/world" + std::to_string(world) + ".rmp");
    binary_reader header{remap};
    auto levels = header.integer<uint32_t>();
    header.integer<uint32_t>();
    model_renderer renderer;
    model_instance instance{std::get<shape_part>(part.content)};
    vec3<int32_t> eye;
    vec3<int32_t> position;
    vec3<int16_t> view_angles;
    vec3<int16_t> angles;
    point(eye);
    point(view_angles);
    point(position);
    point(angles);
    auto camera = rotation_transform(view_angles);
    camera.translation = eye;
    model_view view;
    view.camera = inverse_transform(camera);
    view.fullbright_textures = true;
    auto steps = file.integer<uint8_t>();
    for(unsigned step{0}; step < steps; ++step) {
      auto cell = file.integer<uint16_t>();
      auto fog = file.integer<uint16_t>();
      std::array<int32_t, 4> heights;
      for(auto &v : heights) {
        v = file.integer<int32_t>();
      }
      std::array<vec2<int32_t>, 4> probes;
      for(auto &p : probes) {
        point(p);
      }
      vec3<int32_t> expected_position;
      vec3<int16_t> expected_angles;
      point(expected_position);
      point(expected_angles);
      size_t probe{0};
      conform_to_terrain(position, angles, part.header.radius, [&](auto const &p){
        if(probe >= probes.size() || vec2<int32_t>{p[0], p[1]} != probes[probe]) {
          file.fail("terrain probe position");
        }
        return heights[probe++];
      });
      if(probe != 4 || position != expected_position || angles != expected_angles) {
        file.fail("persistent terrain fit");
      }
      auto placement = rotation_transform(angles);
      placement.translation = position;
      if(!instance.cell_frames().empty()) {
        instance.cell_frames()[0] = cell;
      }
      frame.clear(123);
      std::array<light, 1> lights{default_world_light()};
      model_environment environment{colours, bytes{remap}.subspan(8 + size_t(fog) * levels * 256), lights};
      renderer.draw(frame, part, instance, placement, view, environment, {&atlas, descriptors, images});
      auto expected = file.take(320 * 240);
      if(!std::ranges::equal(frame.pixels(), expected)) {
        file.fail(std::format("root {} world {} step {} pixels", root, world, step));
      }
      ++checked;
    }
  }
  file.require_end();
  std::cout << checked << " original ground-shape frames and terrain fits match exactly\n";
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}

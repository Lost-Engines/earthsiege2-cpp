#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "simulation/animation_thread.h"
#include "simulation/herc_model.h"
#include "simulation/model_math.h"

int main(int argc, char **argv) {
  using earthsiege2::animation_thread;
  using earthsiege2::binary_reader;
  using earthsiege2::bytes;
  using earthsiege2::crc32;
  using earthsiege2::default_world_light;
  using earthsiege2::framebuffer;
  using earthsiege2::herc_model;
  using earthsiege2::inverse_transform;
  using earthsiege2::light;
  using earthsiege2::loadout_slot;
  using earthsiege2::model_environment;
  using earthsiege2::model_renderer;
  using earthsiege2::model_transform;
  using earthsiege2::model_view;
  using earthsiege2::read_file;
  using earthsiege2::read_palette;
  using earthsiege2::resource_store;
  using earthsiege2::rotation_transform;
  using earthsiege2::vec3;
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected resources and actor fixtures"};
    }
    resource_store resources{argv[1]};
    auto const data{read_file(argv[2])};
    binary_reader file{data};
    auto const groups{file.integer<uint32_t>()};
    auto const text{[&]{
      binary_reader name{file.take(file.integer<uint32_t>())};
      return name.cstring();
    }};
    std::array<light, 1> lights{default_world_light()};
    model_renderer renderer;
    framebuffer target{320, 240};
    size_t count{0};
    size_t failures{0};
    for(unsigned int g{0}; g < groups; ++g) {
      auto const stem{text()};
      auto const bank{text()};
      herc_model model{resources, stem, bank};
      std::vector<loadout_slot> slots(file.integer<uint32_t>());
      for(auto &s : slots) {
        s.slot = file.integer<int16_t>();
        s.weapon = file.integer<int16_t>();
      }
      model.equip(slots);
      auto const sequence{file.integer<int32_t>()}, world{file.integer<int32_t>()},
          cases{file.integer<int32_t>()};
      animation_thread thread{model.animation()};
      thread.seek(sequence, 4096);
      thread.apply(model.instance());
      model.instance().update();
      auto const colours{read_palette(resources.read("dpl/world" + std::to_string(world) + ".dpl"))};
      auto const remap{resources.read("rmp/world" + std::to_string(world) + ".rmp")};
      model_environment const environment{colours, bytes{remap}.subspan(8), lights};
      for(int i{0}; i < cases; ++i) {
        model_view view;
        view.actor_detail.bias = file.integer<int32_t>();
        view.texture_mode = file.integer<int32_t>();
        model_transform camera;
        for(auto &v : camera.translation) {
          v = file.integer<int32_t>();
        }
        view.camera = inverse_transform(camera);
        vec3<int16_t> angles;
        for(auto &v : angles) {
          v = file.integer<int32_t>();
        }
        auto const lod{file.integer<int32_t>()};
        auto const expected{file.integer<uint32_t>()};
        target.clear(123);
        auto const actual_lod{model.draw(renderer, target, rotation_transform(angles), view, environment)};
        ++count;
        if(lod != static_cast<int>(actual_lod) || crc32(target.pixels()) != expected) {
          if(failures < 20) {
            auto const id{stem + "-" + std::to_string(!slots.empty()) + "-" + std::to_string(i)};
            std::cerr << id << " differs; LOD " << actual_lod << " expected " << lod << '\n';
            target.save("actor-" + id + ".ppm", colours);
            std::ofstream raw{"actor-" + id + ".raw", std::ios::binary};
            raw.write(reinterpret_cast<char const *>(target.pixels().data()), target.pixels().size());
          }
          ++failures;
        }
        if(i == 0 && !slots.empty()) {
          herc_model bare{resources, stem, bank};
          animation_thread bare_thread{bare.animation()};
          bare_thread.seek(sequence, 4096);
          bare_thread.apply(bare.instance());
          bare.instance().update();
          framebuffer reference{320, 240};
          reference.clear(123);
          bare.draw(renderer, reference, rotation_transform(angles), view, environment);
          for(auto const &slot : slots) {
            model.weapon_cell(slot.slot, 0, false);
          }
          target.clear(123);
          model.draw(renderer, target, rotation_transform(angles), view, environment);
          if(crc32(target.pixels()) != crc32(reference.pixels())) {
            throw std::runtime_error{stem + " removed weapons left geometry or hardpoint placeholders"};
          }
          for(auto const &slot : slots) {
            model.weapon_cell(slot.slot, 0, true);
          }
        }
      }
    }
    file.require_end();
    if(failures) {
      throw std::runtime_error{std::to_string(failures) + " of " + std::to_string(count) +
                               " original actor frames differ"};
    }
    std::cout << count << " complete equipped/bare actor frames match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

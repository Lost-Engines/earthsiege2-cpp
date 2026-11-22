#include <algorithm>
#include <cstdlib>
#include <format>
#include <iostream>
#include "simulation/animation_thread.h"
#include "simulation/herc_model.h"
#include "simulation/model_math.h"
using earthsiege2::animation_thread;
using earthsiege2::binary_reader;
using earthsiege2::bytes;
using earthsiege2::framebuffer;
using earthsiege2::herc_model;
using earthsiege2::inverse_transform;
using earthsiege2::light;
using earthsiege2::light_kind;
using earthsiege2::loadout_slot;
using earthsiege2::model_environment;
using earthsiege2::model_renderer;
using earthsiege2::model_transform;
using earthsiege2::model_view;
using earthsiege2::read_file;
using earthsiege2::read_palette;
using earthsiege2::resource_store;
using earthsiege2::rotation_transform;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"expected resources and model-light fixtures"};
  }
  resource_store resources{argv[1]};
  auto data = read_file(argv[2]);
  binary_reader file{data, "original model lighting"};
  auto magic = file.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), magic.size()} != "ES2LIT01") {
    file.fail("magic");
  }
  auto text{[&]{
    auto b = file.take(file.integer<uint8_t>());
    return std::string{b.begin(), b.end()};
  }};
  auto colours = read_palette(resources.read("dpl/world0.dpl"));
  auto remap = resources.read("rmp/world0.rmp");
  framebuffer frame{320, 240};
  auto cases = file.integer<uint16_t>();
  size_t failures{0};
  for(unsigned test{0}; test < cases; ++test) {
    auto stem = text();
    auto bank = text();
    herc_model model{resources, stem, "dba/" + bank + ".dba"};
    auto fitted = file.integer<uint8_t>();
    auto heading = file.integer<int16_t>();
    auto sequence = file.integer<int16_t>();
    if(sequence >= 0) {
      animation_thread thread{model.animation()};
      thread.seek(sequence, 12000);
      thread.apply(model.instance());
      model.instance().update();
    }
    std::vector<light> lights(file.integer<uint8_t>());
    for(auto &l : lights) {
      l.kind = light_kind(file.integer<uint8_t>());
      l.intensity = file.integer<int32_t>();
      for(auto &v : l.position) v = file.integer<int32_t>();
      for(auto &v : l.direction) v = file.integer<int16_t>();
      l.attenuation = file.integer<int32_t>();
      l.scale = file.integer<int32_t>();
    }
    if(fitted) {
      std::array<loadout_slot, 3> fit{{{0, 3}, {1, 10}, {2, 17}}};
      model.equip(fit);
    }
    model_renderer renderer;
    model_view view;
    model_transform camera;
    camera.translation = {0, -4000, 1800};
    view.camera = inverse_transform(camera);
    model_environment environment{colours, bytes{remap}.subspan(8), lights};
    frame.clear(123);
    model.draw(renderer, frame, rotation_transform({0, 0, heading}), view, environment);
    auto expected = file.take(320 * 240);
    if(!std::ranges::equal(frame.pixels(), expected)) {
      ++failures;
      size_t pixels{0};
      for(size_t i{0}; i < expected.size(); ++i) pixels += expected[i] != frame.pixels()[i];
      std::cerr << std::format("{} fitted {} heading {} sequence {} lights {}: {} pixels differ\n",
                               stem, fitted, heading, sequence, lights.size(), pixels);
    }
  }
  file.require_end();
  if(failures) {
    file.fail(std::format("{} of {} model-light frames differ", failures, cases));
  }
  std::cout << cases << " original equipped-model lighting frames match exactly\n";
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}

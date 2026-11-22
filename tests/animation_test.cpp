#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "resources/resource_store.h"
#include "simulation/animation_thread.h"
#include "simulation/fixed_math.h"
#include "simulation/model_instance.h"

namespace {
using earthsiege2::animation_state;
using earthsiege2::animation_thread;
using earthsiege2::binary_reader;
using earthsiege2::model_instance;
using earthsiege2::model_transform;
using earthsiege2::read_file;
using earthsiege2::read_model;
using earthsiege2::resource_store;
using earthsiege2::shape_part;
using earthsiege2::wrap_word;

auto read_transform(binary_reader &file, bool wide = false)->model_transform {
  model_transform result;
  for(auto &v : result.basis) v = wide ? wrap_word(file.integer<int32_t>()) : file.integer<int16_t>();
  result.type = wide ? static_cast<uint8_t>(file.integer<int32_t>()) : file.integer<uint8_t>();
  result.flags = wide ? static_cast<uint8_t>(file.integer<int32_t>()) : file.integer<uint8_t>();
  for(auto &v : result.translation) v = file.integer<int32_t>();
  return result;
}

void equal(model_transform const &a, model_transform const &b, std::string const &label) {
  if(a.basis != b.basis || a.type != b.type || a.translation != b.translation) throw std::runtime_error{label + " transform differs"};
}

auto fields(animation_state const &s)->std::array<int16_t, 23> {
  return {s.sequence, s.frame, s.next_sequence, s.next_frame, s.armed_frame, s.destination, s.destination_frame,
    s.transition_duration, s.transition_key, s.request, s.request_frame, s.request_flags, s.offset, s.duration,
    static_cast<int16_t>(s.ground), s.movement.translation[0], s.movement.translation[1], s.movement.translation[2],
    wrap_word(s.movement.rotation[0]), wrap_word(s.movement.rotation[1]), wrap_word(s.movement.rotation[2]), s.rate, s.flags};
}
} // anonymous namespace

int main(int argc, char **argv) {
  try {
    if(argc != 3) throw std::runtime_error{"expected data and animation fixture"};
    resource_store resources{argv[1]};
    auto const bytes{read_file(argv[2])};
    binary_reader file{bytes};
    auto const integer{[&]{return file.integer<int32_t>();}};
    auto const count{file.integer<uint32_t>()};
    size_t snapshots{0};
    for(unsigned int i{0}; i < count; ++i) {
      binary_reader name{file.take(integer())};
      auto const key{name.cstring()};
      auto const model{read_model(resources.read(key))};
      auto const &shape{std::get<shape_part>(model.roots.at(integer()).content)};
      int const cases{integer()};
      for(int j{0}; j < cases; ++j) {
        animation_thread thread{*shape.animation};
        model_instance instance{shape};
        int const operations{integer()};
        for(int k{0}; k < operations; ++k) {
          auto const label{key + " case " + std::to_string(j) + " operation " + std::to_string(k)};
          switch(integer()) {
          case 0:
            {
            int16_t const s{wrap_word(integer())};
            int16_t const f{wrap_word(integer())};
            int16_t const t{wrap_word(integer())};
            thread.set(s, f, t);
            break;
          }
          case 1:
            {
            int16_t const s{wrap_word(integer())};
            int16_t const f{wrap_word(integer())};
            int16_t const flags{wrap_word(integer())};
            thread.target(s, f, flags);
            break;
          }
          case 2:
            thread.set_rate(wrap_word(integer()));
            break;
          case 3:
            thread.step(wrap_word(integer()));
            break;
          case 4:
            {
            int16_t const s{wrap_word(integer())};
            int16_t const f{wrap_word(integer())};
            thread.seek(s, f);
            break;
          }
          case 5:
            thread.seed(read_transform(file, true));
            break;
          default:
            throw std::runtime_error{"unknown fixture operation"};
          }
          auto const actual{fields(thread.state())};
          for(size_t field{0}; field < 23; ++field) {
            auto const expected{file.integer<int16_t>()};
            if(actual[field] != expected) throw std::runtime_error{label + " field " + std::to_string(field) + " expected " + std::to_string(expected) + " got " + std::to_string(actual[field])};
          }
          equal(thread.state().root, read_transform(file), label + " root");
          equal(thread.world(), read_transform(file), label + " world");
          if(thread.elapsed() != integer()) throw std::runtime_error{label + " elapsed differs"};
          instance.reset_pose();
          thread.apply(instance);
          if(integer() != static_cast<int>(instance.poses().size() * 6)) throw std::runtime_error{label + " pose count differs"};
          for(auto const &pose : instance.poses()) {
            for(auto v : pose.rotation) {
              if(wrap_word(v) != file.integer<int16_t>()) throw std::runtime_error{label + " rotation differs"};
            }
            for(auto v : pose.translation) {
              if(v != file.integer<int16_t>()) throw std::runtime_error{label + " translation differs"};
            }
          }
          ++snapshots;
        }
      }
    }
    file.require_end();
    std::cout << count << " animation lists, " << snapshots << " original states and poses match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

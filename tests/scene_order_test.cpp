#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "render/scene_order.h"
#include "resources/binary_reader.h"

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::draw_cell;
  using earthsiege2::order_cell;
  using earthsiege2::pick_draw_cell;
  using earthsiege2::read_file;
  using earthsiege2::scene_object;
  using earthsiege2::scene_order_view;
  using earthsiege2::submit_scene;
  using earthsiege2::vec2;
  using earthsiege2::vec3;
  try {
    if(argc != 2) throw std::runtime_error{"expected scene order fixtures"};
    auto const data{read_file(argv[1])};
    binary_reader file{data};
    auto const cases{file.integer<uint32_t>()};
    auto const value{[&]{return file.integer<int32_t>();}};
    auto const ids{[&]{
      std::vector<size_t> r(value());
      for(auto &v : r) v = value();
      return r;
    }};
    auto const cell{[&]()->draw_cell {
      auto const x{value()};
      auto const y{value()};
      return x < 0 ? draw_cell{} : vec2<int32_t>{x, y};
    }};
    for(unsigned int i{0}; i < cases; ++i) {
      scene_order_view view;
      view.cell_shift = value();
      for(auto &v : view.dimensions) v = value();
      for(auto &v : view.camera) v = value();
      view.cell_bounds = {value(), value(), value(), value()};
      auto const visible{value()};
      auto const attached{value()};
      if(attached >= 0) view.attached = attached;
      view.visibility = value();
      std::optional<bool> const face{visible < 0 ? std::optional<bool>{} : visible != 0};
      std::vector<scene_object> objects(value());
      for(auto &o : objects) {
        o.id = value();
        o.pool = value();
        o.tag = value();
        for(auto &v : o.position) v = value();
        o.radius = value();
        o.body_radius = value();
        auto const aim{value()};
        if(aim >= 0) o.aim_height = aim;
        o.waiting = value();
        o.hidden = value();
        auto const owner{value()};
        if(owner >= 0) o.owner = owner;
      }
      for(size_t j{0}; j < 8; ++j) {
        if(pick_draw_cell(view, objects[j].position, objects[j].radius, face) != cell()) throw std::runtime_error{"scene cell choice differs"};
      }
      auto const actual{submit_scene(view, objects, [&](auto const &){return face;})};
      auto const buckets{value()};
      if(actual.buckets.size() != static_cast<size_t>(buckets)) throw std::runtime_error{"scene bucket count differs"};
      for(int j{0}; j < buckets; ++j) {
        auto const expected_cell{cell()};
        auto const expected_ids{ids()};
        auto const &bucket{actual.buckets[j]};
        if(bucket.cell != expected_cell || bucket.objects != expected_ids) throw std::runtime_error{"scene bucket filing differs"};
        auto const entries{order_cell(view, objects, bucket.objects)};
        auto const count{value()};
        if(entries.size() != static_cast<size_t>(count)) throw std::runtime_error{"scene draw count differs"};
        for(auto const &e : entries) {
          auto const id{value()};
          auto const ground{value()};
          vec3<int32_t> p;
          for(auto &v : p) v = value();
          auto const radius{value()};
          auto const distance{value()};
          if(e.id != static_cast<size_t>(id) || e.ground != bool(ground) || e.position != p || e.radius != radius || e.distance != distance) throw std::runtime_error{"scene draw entry differs"};
        }
      }
      if(actual.outside != ids()) throw std::runtime_error{"scene outside bucket differs"};
      auto const count{value()};
      if(actual.cached.size() != static_cast<size_t>(count)) throw std::runtime_error{"scene cache count differs"};
      for(auto const &[id, position] : actual.cached) {
        auto const expected_id{value()};
        auto const expected{cell()};
        if(id != static_cast<size_t>(expected_id) || position != expected) throw std::runtime_error{"scene owner cache differs"};
      }
    }
    file.require_end();
    std::cout << cases << " original mixed-pool scene submissions and per-cell draw orders match\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

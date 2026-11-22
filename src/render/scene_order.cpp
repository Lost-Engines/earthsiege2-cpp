#include "scene_order.h"
#include <algorithm>
#include <stdexcept>
#include "simulation/fixed_math.h"

namespace earthsiege2 {
namespace {

auto object_for(std::span<scene_object const> objects, size_t id)->scene_object const & {
  auto const it{std::ranges::find(objects, id, &scene_object::id)};
  if(it == objects.end()) throw std::runtime_error{"scene object reference is missing"};
  return *it;
}

auto difference(vec3<int32_t> const &a, vec3<int32_t> const &b)->vec3<int32_t> {
  vec3<int32_t> result;
  for(size_t i{0}; i < 3; ++i) result[i] = wrap_long(static_cast<int64_t>(a[i]) - b[i]);
  return result;
}

} // anonymous namespace

auto pick_draw_cell(scene_order_view const &view, vec3<int32_t> const &position, int32_t radius, std::optional<bool> face_visible)->draw_cell {
  vec2<int32_t> const own{position[0] >> view.cell_shift, position[1] >> view.cell_shift};
  vec2<int32_t> const viewer{view.camera[0] >> view.cell_shift, view.camera[1] >> view.cell_shift};
  auto cell{own};
  for(size_t i{0}; i < 2; ++i) {
    if(own[i] > viewer[i]) {
      if(position[i] < own[i] * (1 << view.cell_shift) + radius) --cell[i];
    } else if(own[i] < viewer[i] && position[i] > (own[i] + 1) * (1 << view.cell_shift) - radius) ++cell[i];
  }
  if(cell != own) {
    if(face_visible == false) cell = own;
    if(cell[0] == view.cell_bounds.left - 1 || cell[0] == view.cell_bounds.right + 1) cell[0] = own[0];
    if(cell[1] == view.cell_bounds.top - 1 || cell[1] == view.cell_bounds.bottom + 1) cell[1] = own[1];
  }
  for(size_t i{0}; i < 2; ++i) {
    if(cell[i] < 0 || cell[i] >= view.dimensions[i]) return {};
  }
  return cell;
}

auto terrain_face_visible(terrain const &ground, vec3<int32_t> const &position, vec3<int32_t> const &camera)->std::optional<bool> {
  int const x{position[0] >> ground.cell_shift()};
  int const y{position[1] >> ground.cell_shift()};
  if(!ground.valid(x, y)) return {};
  auto const &cell{ground.cell(x, y)};
  int const size{1 << ground.cell_shift()};
  int const fx{position[0] - x * size};
  int const fy{position[1] - y * size};
  bool const far{cell.diagonal == 2 ? fx > fy : size - fx < fy};
  auto const &normal{far ? cell.far_normal : cell.near_normal};
  auto const delta{difference(camera, position)};
  int64_t dot{0};
  for(size_t i{0}; i < 3; ++i) dot += static_cast<int64_t>(normal[i]) * delta[i];
  return wrap_long(dot) > 0;
}

auto scene_distance_limit(scene_object const &object, int32_t visibility)->int32_t {
  int const factor{object.tag == 0 ? 900 : object.tag == 8 ? 1000 : object.tag == 5 && object.radius >= 7000 ? 1200 : 800};
  return fixed_multiply(visibility, factor, 10);
}

auto submit_scene(scene_order_view const &view, std::span<scene_object const> objects,
                  std::function<std::optional<bool>(vec3<int32_t> const &)> const &face)->scene_submission {
  scene_submission result;
  auto const add{[&](size_t id, draw_cell cell){
    if(!cell) {
      result.outside.push_back(id);
      return;
    }
    auto it{std::ranges::find(result.buckets, *cell, &scene_bucket::cell)};
    if(it == result.buckets.end()) {
      result.buckets.push_back({*cell, {id}});
    } else {
      it->objects.push_back(id);
    }
  }};
  for(int pool{0}; pool < 10; ++pool) {
    // The original clears its no-cell bucket at the start of structure filing.
    if(pool == 1) result.outside.clear();
    for(auto const &o : objects) {
      if(o.pool != pool) continue;
      if(!pool && fast_distance(difference(o.position, view.camera)) >= 30000) continue;
      if(pool >= 1 && pool <= 3 && o.waiting) continue;
      if(pool == 5 && o.hidden) continue;
      draw_cell cell;
      if((pool == 2 || pool == 5 || pool == 8) && o.owner) {
        auto const it{std::ranges::find_if(result.cached, [&](auto const &pair){return pair.first == o.owner;})};
        if(it == result.cached.end()) throw std::runtime_error{"scene owner has no draw-cell cache"};
        cell = it->second;
      } else {
        cell = pick_draw_cell(view, o.position, pool >= 1 && pool <= 3 ? o.body_radius : o.radius, face(o.position));
      }
      add(o.id, cell);
      if(pool >= 1 && pool <= 3) result.cached.emplace_back(o.id, cell);
    }
  }
  return result;
}

auto order_cell(scene_order_view const &view, std::span<scene_object const> objects, std::span<size_t const> ids)->std::vector<scene_entry> {
  std::vector<scene_entry> ground;
  std::vector<scene_entry> entries;
  for(auto id : ids) {
    auto const &o{object_for(objects, id)};
    if(o.tag == 9) {
      ground.push_back({id, true, {}, 0, 0});
      continue;
    }
    if(view.attached == id) continue;
    auto position{o.position};
    if(o.tag == 5 || o.tag == 7) position[2] += o.aim_height.value_or(500);
    auto const distance{fast_distance(difference(position, view.camera))};
    if(distance <= scene_distance_limit(o, view.visibility)) entries.push_back({id, false, position, o.radius, distance});
  }
  std::ranges::reverse(entries);
  std::ranges::stable_sort(entries, std::greater<>{}, &scene_entry::distance);
  ground.insert(ground.end(), entries.begin(), entries.end());
  return ground;
}

} // namespace earthsiege2

#pragma once
#include <functional>
#include <optional>
#include "render/terrain_region.h"
#include "simulation/terrain.h"

namespace earthsiege2 {

struct scene_object {
  size_t id{};
  int pool{}, tag{};
  vec3<int32_t> position{};
  int32_t radius{}, body_radius{};
  std::optional<int32_t> aim_height;
  bool waiting{}, hidden{};
  std::optional<size_t> owner;
};

struct scene_order_view {
  unsigned int cell_shift{};
  vec2<int32_t> dimensions{};
  vec3<int32_t> camera{};
  rectangle cell_bounds{};
  std::optional<size_t> attached;
  int32_t visibility{};
};

using draw_cell = std::optional<vec2<int32_t>>;
struct scene_bucket { vec2<int32_t> cell; std::vector<size_t> objects; };
struct scene_submission {
  std::vector<scene_bucket> buckets;
  std::vector<size_t> outside;
  std::vector<std::pair<size_t, draw_cell>> cached;
};
struct scene_entry {
  size_t id{};
  bool ground{};
  vec3<int32_t> position{};
  int32_t radius{}, distance{};
};

/// Face visibility is tested at the object's position only when filing moves it.
auto pick_draw_cell(scene_order_view const &view, vec3<int32_t> const &position, int32_t radius,
                    std::optional<bool> face_visible)->draw_cell;
auto terrain_face_visible(terrain const &ground, vec3<int32_t> const &position, vec3<int32_t> const &camera)->std::optional<bool>;
auto scene_distance_limit(scene_object const &object, int32_t visibility)->int32_t;
auto submit_scene(scene_order_view const &view, std::span<scene_object const> objects,
                  std::function<std::optional<bool>(vec3<int32_t> const &)> const &face)->scene_submission;
auto order_cell(scene_order_view const &view, std::span<scene_object const> objects,
                std::span<size_t const> ids)->std::vector<scene_entry>;

} // namespace earthsiege2

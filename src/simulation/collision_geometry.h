#pragma once
#include "resources/collision.h"
namespace earthsiege2 {
struct component_hit {
  int32_t distance{};
  int16_t component{};
  bool operator==(component_hit const &) const = default;
};
auto cluster_bound(std::span<std::array<int16_t, 4> const> spheres) -> std::array<int16_t, 4>;
class collision_geometry {
  struct bounded_cluster {
    collision_cluster source;
    std::array<int16_t, 4> bound;
  };
  struct node {
    int16_t part;
    std::vector<bounded_cluster> clusters;
  };
  std::vector<node> data;

public:
  explicit collision_geometry(std::vector<collision_node> source);
  auto hit(model_part const &shape, std::span<model_transform const> nodes, model_transform const &ray_frame,
           int32_t limit, int16_t slack, std::span<int16_t const> health) const
      -> std::optional<component_hit>;
};
auto grid_height(collision_heightfield const &grid, vec3<int32_t> const &point, int16_t radius) -> int32_t;
auto grid_ray(collision_heightfield const &grid, vec3<int32_t> const &start, vec3<int32_t> const &end,
              int16_t radius) -> std::optional<vec3<int32_t>>;
auto grid_ray_distance(collision_heightfield const &grid, model_transform const &object,
                       int32_t object_radius, model_transform const &ray, int32_t length, int16_t slack)
    -> std::optional<int32_t>;
} // namespace earthsiege2

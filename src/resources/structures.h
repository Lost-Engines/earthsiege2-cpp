#pragma once
#include "resources/model.h"

namespace earthsiege2 {

// Base_Construct selects GroundVehicle for these catalogue entries.
constexpr auto ground_vehicle_type(int type)->bool {
  return (type >= 45 && type <= 52) || (type >= 55 && type <= 61);
}

struct structure_component {
  int16_t maximum_damage{0};
  int16_t cell_sequence{0};
  int16_t death_effect{0};
  int16_t fire_shape{0};
  int16_t debris{0};
  vec3<int16_t> fire_point{};
  vec3<int16_t> position{};
  vec3<int16_t> smoke_spread{};
  int16_t parent{0};
};

struct structure_type {
  int16_t retained{0};
  int16_t shape{0};
  int16_t hulk{0};
  int16_t threads{0};
  int16_t fire_shape{0};
  vec3<int16_t> fire_point{};
  int16_t death_effect{0};
  std::vector<structure_component> components;
  std::array<int16_t, 3> tail_retained{};
  int16_t invulnerable{0};
  std::array<int16_t, 2> thread_rates{};
  int16_t cell_sequence{0};
  int16_t cell_interval{0};
  int16_t silhouette{0};
  int16_t hit_radius{0};
  int16_t aim_height{0};
  int16_t armament{0};
  int16_t collision{0};
  int16_t vehicle{0};
};

auto read_structure_types(bytes data)->std::vector<structure_type>;
auto read_mobile_formations(bytes data, bool flyers)->std::vector<std::vector<vec3<int32_t>>>;

} // namespace earthsiege2

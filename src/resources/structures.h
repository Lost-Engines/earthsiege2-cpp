#pragma once
#include "resources/model.h"

namespace earthsiege2 {

// Base_Construct selects GroundVehicle for these catalogue entries.
constexpr auto ground_vehicle_type(int type) -> bool {
  return (type >= 45 && type <= 52) || (type >= 55 && type <= 61);
}

struct structure_component {
  int16_t maximum_damage{}, cell_sequence{}, death_effect{}, fire_shape{}, debris{};
  vec3<int16_t> fire_point{}, position{}, smoke_spread{};
  int16_t parent{};
};

struct structure_type {
  int16_t retained{}, shape{}, hulk{}, threads{}, fire_shape{};
  vec3<int16_t> fire_point{};
  int16_t death_effect{};
  std::vector<structure_component> components;
  std::array<int16_t, 3> tail_retained{};
  int16_t invulnerable{};
  std::array<int16_t, 2> thread_rates{};
  int16_t cell_sequence{}, cell_interval{}, silhouette{}, hit_radius{}, aim_height{}, armament{}, collision{}, vehicle{};
};

auto read_structure_types(bytes data)->std::vector<structure_type>;
auto read_mobile_formations(bytes data, bool flyers)->std::vector<std::vector<vec3<int32_t>>>;

} // namespace earthsiege2

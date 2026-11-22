#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct flight_parameters {
  int16_t pitch_cap{0};
  int16_t roll_cap{0};
  int16_t yaw_cap{0};
  int16_t pitch_command_cap{0};
  int16_t turn_command_cap{0};
  int16_t airspeed_closing{0};
  int16_t retained{0};
  int32_t ceiling_slope{0};
  int32_t angular_damping{0};
  int32_t pitch_level_shift{0};
  int32_t roll_level_shift{0};
  int32_t bank_heading_shift{0};
  int32_t max_altitude{0};
  int32_t idle_altitude{0};
  int32_t max_speed{0};
  int32_t idle_speed{0};
  int32_t drag{0};
};
auto read_flight_parameters(bytes data)->flight_parameters;
struct flight_state {
  vec3<int32_t> body{};
  vec3<int32_t> world{};
  vec3<int16_t> rates{};
  int16_t throttle{0};
  vec3<int16_t> angles{};
  vec3<int32_t> position{};
  model_transform inverse;
  int32_t bank_rate{0};
};
class flight_controller {
  flight_parameters p;
  flight_state s;

public:
  flight_controller(flight_parameters const &parameters, vec3<int16_t> const &angles,
                    vec3<int32_t> const &position, int32_t speed, int16_t throttle);
  void control(std::array<int32_t, 4> const &axes, std::array<bool, 4> const &damage, int16_t delta,
               bool lever = false, int32_t ground = 0);
  auto parameters() const->flight_parameters const& {
    return p;
  }
  auto state()->flight_state& {
    return s;
  }
  auto state() const->flight_state const& {
    return s;
  }
};
} // namespace earthsiege2

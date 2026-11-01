#pragma once
#include "resources/model.h"
namespace earthsiege2 {
struct flight_parameters {
  int16_t pitch_cap{}, roll_cap{}, yaw_cap{}, pitch_command_cap{}, turn_command_cap{}, airspeed_closing{},
      retained{};
  int32_t ceiling_slope{}, angular_damping{}, pitch_level_shift{}, roll_level_shift{}, bank_heading_shift{},
      max_altitude{}, idle_altitude{}, max_speed{}, idle_speed{}, drag{};
};
auto read_flight_parameters(bytes data) -> flight_parameters;
struct flight_state {
  vec3<int32_t> body{}, world{};
  vec3<int16_t> rates{};
  int16_t throttle{};
  vec3<int16_t> angles{};
  vec3<int32_t> position{};
  model_transform inverse;
  int32_t bank_rate{};
};
class flight_controller {
  flight_parameters p;
  flight_state s;

public:
  flight_controller(flight_parameters const &parameters, vec3<int16_t> const &angles,
                    vec3<int32_t> const &position, int32_t speed, int16_t throttle);
  void control(std::array<int32_t, 4> const &axes, std::array<bool, 4> const &damage, int16_t delta,
               bool lever = false, int32_t ground = 0);
  auto parameters() const -> flight_parameters const & {
    return p;
  }
  auto state() -> flight_state & {
    return s;
  }
  auto state() const -> flight_state const & {
    return s;
  }
};
} // namespace earthsiege2

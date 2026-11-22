#pragma once
#include "simulation/projectile_motion.h"
namespace earthsiege2 {
struct beam_tracer {
  int16_t subtype{0};
  int16_t timer{56};
  int owner{0};
  int quads{0};
  bool jagged{false};
  vec3<int32_t> position{};
  std::vector<vec3<int32_t>> points;
};
class beam_world {
public:
  virtual ~beam_world() = default;
  virtual auto hit(projectile_ray const &ray)->int32_t = 0;
  virtual void sound(int id, vec3<int32_t> const &position) = 0;
};
auto fire_beam(int16_t subtype, model_transform &frame, int32_t range, int16_t power, int owner,
               beam_type const &type, projectile_type const &projectile, random_state &random,
               beam_world &world)->std::vector<beam_tracer>;
auto tick_beam(beam_tracer &tracer, int16_t delta)->bool;
} // namespace earthsiege2

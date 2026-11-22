#pragma once
#include "resources/model.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
struct drop_pod {
  vec3<int32_t> position{};
  vec3<int16_t> velocity{};
  int16_t pitch{0};
  int16_t heading{0};
  bool landed{false};
  bool obstructed{false};
  int32_t progress{0};
  bool whistled{false};
  uint16_t frame{0};
  int group{-1};
};
class drop_pod_world {
public:
  virtual ~drop_pod_world() = default;
  virtual auto ground(vec3<int32_t> const &p)->int32_t = 0;
  virtual void sound(int id, vec3<int32_t> const &p) = 0;
  virtual auto blast(vec3<int32_t> const &p, int radius, int16_t damage)->bool = 0;
  virtual void release_group(int group, vec3<int32_t> const &p) = 0;
  virtual void mark_ground(int shape, vec3<int32_t> const &p) = 0;
};
auto launch_drop_pod(vec3<int32_t> const &target, int group, random_state &random)->drop_pod;
auto tick_drop_pod(drop_pod &pod, int16_t delta, uint16_t frame_count, vec3<int32_t> const &camera,
                   drop_pod_world &world)->bool;
} // namespace earthsiege2

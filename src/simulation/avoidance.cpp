#include "avoidance.h"
#include <algorithm>
#include "fixed_math.h"
#include "model_math.h"
namespace earthsiege2 {
void avoid_obstacles(avoidance_state const &self, std::span<avoidance_body const> others,
                     std::span<vec2<int32_t> const> firing_line, steering_command &command,
                     bool ignore_probes, avoidance_world &world) {
  if((!self.speed && !command.speed) || (command.speed < 0 && !self.unstick)) {
    return;
  }
  std::array<int32_t, 2> nearest{22000, 22000};
  std::array<bool, 2> firing{};
  if(!ignore_probes) {
    auto frame = rotation_transform(self.angles);
    frame.translation = self.position;
    // The original flattens both probes at the HERC's own ground height.
    auto ground = world.height(self.position);
    for(size_t side = 0; side < 2; ++side) {
      auto sign = side ? 1 : -1;
      auto start = transform_point({sign * 1500, 0, 0}, frame);
      auto end = transform_point({sign * 10000, 20000, 0}, frame);
      start[2] = end[2] = ground;
      if(auto distance = world.shape(start, end)) {
        nearest[side] = std::min(nearest[side], *distance);
      }
      if(auto hit = world.terrain(start, end)) {
        nearest[side] = std::min(nearest[side], fast_distance_2d(wrap_long(int64_t((*hit)[0]) - start[0]),
                                                                 wrap_long(int64_t((*hit)[1]) - start[1])));
      }
    }
    for(auto const &other : others) {
      if(other.id == self.id || other.pending || !other.collision_radius) {
        continue;
      }
      vec3<int32_t> delta{};
      for(size_t i = 0; i < 3; ++i) {
        delta[i] = wrap_long(int64_t(self.position[i]) - other.position[i]);
      }
      auto distance = fixed_multiply(2000, fast_distance(delta), 10);
      auto error = wrap_word(point_bearing(other.position, self.position) - self.angles[2]);
      if(angle_magnitude(error) < 8192) {
        auto side = error < 0 ? 1 : 0;
        nearest[side] = std::min(nearest[side], distance);
      }
    }
  }
  if(self.leader_player) {
    for(auto const &point : firing_line) {
      auto distance = fixed_multiply(1000,
                                     fast_distance_2d(wrap_long(int64_t(point[0]) - self.position[0]),
                                                      wrap_long(int64_t(point[1]) - self.position[1])),
                                     10);
      auto error = wrap_word(point_bearing({point[0], point[1], 0}, self.position) - self.angles[2]);
      if(angle_magnitude(error) < 12288) {
        auto side = error < 0 ? 1 : 0;
        if(distance < nearest[side]) {
          nearest[side] = distance;
          firing[side] = true;
        }
      }
    }
  }
  if(self.backing && nearest[0] == 22000 && nearest[1] == 22000) {
    nearest[self.bias > 0 ? 0 : 1] = 16500;
  }
  if(std::min(nearest[0], nearest[1]) < 22000) {
    if(self.backing && std::max(nearest[0], nearest[1]) < 22000) {
      nearest[0] = wrap_long(int64_t(nearest[0]) + self.bias);
    }
    auto side = nearest[1] < nearest[0] ? 1 : 0;
    auto closest = nearest[side];
    auto gain = firing[side] ? 1000 : 700;
    auto steer = wrap_long((22000 - int64_t(closest)) * gain) / 22000;
    command.turn = wrap_word(command.turn + (side ? steer : -steer));
    if(closest < (firing[side] ? 3000 : 0)) {
      command.speed = self.reverse_speed;
    }
  }
}
} // namespace earthsiege2

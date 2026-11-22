#include "view_camera.h"
#include <algorithm>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
void camera_trail::prime(camera_pose const &pose) {
  samples.fill(pose);
  lengths.fill(324);
  cursor = 0;
}
void camera_trail::record(camera_pose const &pose, int16_t delta) {
  samples[cursor] = pose;
  lengths[cursor] = integrate(1024, delta);
  cursor = (cursor + 1) % 50;
}
auto camera_trail::delayed() const->camera_pose {
  if(std::ranges::none_of(lengths, [](int v){ return v > 0; })) {
    return samples[(cursor + 49) % 50];
  }
  int index = (cursor + 49) % 50, remaining = 8000;
  while(remaining > lengths[index]) {
    remaining -= lengths[index];
    index = (index + 49) % 50;
  }
  int fraction = int(int64_t(remaining) * 65536 / lengths[index]);
  auto const &a = samples[index];
  auto const &b = samples[(index + 1) % 50];
  camera_pose out;
  for(size_t i = 0; i < 3; ++i) {
    out.position[i] =
        wrap_long(int64_t(b.position[i]) +
                  fixed_multiply(wrap_long(int64_t(a.position[i]) - b.position[i]), fraction, 16));
    out.angles[i] =
        wrap_word(int(b.angles[i]) + fixed_multiply(wrap_word(int(a.angles[i]) - b.angles[i]), fraction, 16));
  }
  return out;
}
void view_camera::attach(vec3<int16_t> const &offset) {
  if(locked) {
    return;
  }
  centre = offset;
  distance = speed = 0;
  orbit = {};
  rates = {};
  mode = 1;
}
void view_camera::steer(int16_t horizontal, int16_t vertical, bool trigger) {
  if(locked || (mode != 0 && mode != 1)) {
    return;
  }
  rates[2] = approach(rates[2], int(mode == 0 ? wrap_word(-int(horizontal)) : horizontal) * 8, 192).first;
  speed = approach(speed, trigger ? int(mode == 0 ? wrap_word(-int(vertical)) : vertical) * 4 : 0, 80).first;
  rates[0] = approach(rates[0], trigger ? 0 : int(vertical) * 8, 192).first;
}
void view_camera::update(camera_pose const &subject, camera_trail const &trail,
                         std::function<int32_t(vec2<int32_t>)> const &height,
                         std::function<std::optional<vec3<int16_t>>(vec2<int32_t>)> const &normal) {
  if(mode == 3) {
    static_cast<camera_pose &>(*this) = trail.delayed();
    return;
  }
  if(mode != 0 && mode != 1) {
    return;
  }
  auto turn = [&](vec3<int16_t> &a){
    for(size_t i = 0; i < 3; ++i) {
      a[i] = wrap_word(int(a[i]) + rates[i]);
    }
    if(a[0] > 12288 || a[0] < -12288) {
      a[0] = std::clamp<int16_t>(a[0], -12288, 12288);
      rates[0] = 0;
    }
  };
  if(mode == 0) {
    turn(angles);
    auto frame = rotation_transform(angles);
    frame.translation = position;
    auto moved = transform_point({0, speed, 0}, frame);
    auto n = normal({position[0], position[1]});
    int slope = n ? wrap_word(fast_distance_2d((*n)[0], (*n)[1])) : 0;
    int floor = wrap_long(int64_t(height({position[0], position[1]})) + fixed_multiply(500, slope, 10) + 550);
    moved[2] = std::max(moved[2], floor);
    position = moved;
    return;
  }
  int16_t previous_pitch = angles[0];
  distance = std::clamp<int16_t>(wrap_word(int(distance) + speed), 2500, 30000);
  turn(orbit);
  angles = orbit;
  angles[2] = wrap_word(int(angles[2]) + subject.angles[2]);
  auto object = rotation_transform(subject.angles);
  object.translation = subject.position;
  auto origin = transform_point(vector_cast<int32_t>(centre), object);
  auto place = [&]{
    auto offset = rotate_vector({0, -int(distance), 0}, rotation_transform(angles));
    for(size_t i = 0; i < 3; ++i) {
      position[i] = wrap_long(int64_t(origin[i]) + offset[i]);
    }
  };
  place();
  int floor = wrap_long(int64_t(height({position[0], position[1]})) + 550);
  if(position[2] < floor) {
    position[2] = floor;
    if(rates[0] > 0) {
      orbit[0] = wrap_word(int(orbit[0]) - rates[0]);
      rates[0] = 0;
      angles[0] = previous_pitch;
      place();
      position[2] = std::max(position[2], wrap_long(int64_t(height({position[0], position[1]})) + 550));
    }
  }
}
} // namespace earthsiege2

#include "walk_contacts.h"
#include <algorithm>
#include <cstdlib>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto vehicle_contact(contact_body const &a, std::span<contact_body const> others,
                     std::function<void(int)> const &bump,
                     std::function<bool(vec3<int32_t> const &, int16_t)> const &volume)->bool {
  for(auto const &b : others) {
    if(b.id == a.id || b.waiting || !b.collision_radius) {
      continue;
    }
    vec3<int32_t> delta;
    for(size_t i{0}; i < 3; ++i) {
      delta[i] = wrap_long(int64_t(a.position[i]) - b.position[i]);
    }
    if(fast_distance(delta) < int(a.body_radius) + b.collision_radius) {
      bump(b.id);
      return true;
    }
  }
  return volume(a.position, a.body_radius);
}
auto walking_contact(contact_body const &a, std::span<contact_body const> others, slide_state &slide,
                     random_state &random, walk_contact_world &world)->walk_contact_result {
  walk_contact_result result;
  for(auto const &b : others) {
    if(b.id == a.id || b.waiting) {
      continue;
    }
    vec3<int32_t> delta;
    for(size_t i{0}; i < 3; ++i) {
      delta[i] = wrap_long(int64_t(a.position[i]) - b.position[i]);
    }
    auto d = fast_distance(delta);
    if(b.kind == 1 && d < b.body_radius) {
      result.building = b.id;
    }
    if(!b.collision_radius || d >= int(a.body_radius) + b.collision_radius) {
      continue;
    }
    world.bump(b.id);
    result.blocked = true;
    if(b.kind == 0) {
      auto velocity = rotate_vector({0, b.speed, 0}, rotation_transform(b.angles));
      auto relative = rotate_vector(velocity, inverse_transform(rotation_transform(a.angles)))[1];
      auto momentum =
          wrap_long(int64_t(fixed_multiply(a.mass, a.speed, 10)) - fixed_multiply(b.mass, relative, 10));
      auto damage = fixed_multiply(300, momentum, 10);
      if(damage > 200) {
        vec3<int32_t> centre;
        for(size_t i{0}; i < 3; ++i) {
          centre[i] = wrap_long(int64_t(a.position[i]) + b.position[i]) >> 1;
        }
        // The original uses model-space eye height here, without world altitude.
        centre[2] = std::min(a.eye_height, b.eye_height);
        world.blast(a.id, wrap_word(damage), centre, 1200, b.id);
        world.blast(b.id, wrap_word(damage), centre, 1200, a.id);
      }
    }
    return result;
  }
  if(world.volume(a.position, a.body_radius)) {
    result.blocked = true;
    return result;
  }
  auto normal = world.normal(a.position);
  bool steep = !normal || std::abs(int((*normal)[2])) < 1450;
  if(!a.player) {
    result.blocked = steep;
    return result;
  }
  if(steep) {
    // Off-map ground can have no normal. Retail dereferences it when sliding;
    // treat that unsupported surface as blocked instead.
    if(!normal || (!slide.active && a.position[2] > slide.previous_height)) {
      result.blocked = true;
      return result;
    }
    slide.active = true;
    for(size_t i{0}; i < 2; ++i) {
      slide.velocity[i] = wrap_long(int64_t(slide.velocity[i]) + fixed_multiply(10, (*normal)[i], 10));
    }
  } else if(slide.active) {
    slide.active = false;
    auto speed = fast_distance_2d(slide.velocity[0], slide.velocity[1]);
    if(speed > 250) {
      static std::array<int, 4> constexpr scales{400, 800, 1200, 1600};
      auto damage = fixed_multiply(scales.at(slide.difficulty), speed, 10);
      for(int16_t part{7}; part < 13; ++part) {
        world.component(a.id, part, wrap_word(random.bounded(wrap_word(damage * 3)) + int64_t(damage)));
      }
      world.shake(0);
      world.local_sound(41);
    }
    slide.velocity = {};
  }
  return result;
}
} // namespace earthsiege2

#pragma once
#include <functional>
#include "resources/model.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
struct contact_body {
  int id{0};
  int16_t kind{0};
  vec3<int32_t> position{};
  vec3<int16_t> angles{};
  int16_t speed{0};
  int16_t mass{0};
  int16_t eye_height{0};
  int16_t body_radius{0};
  int16_t collision_radius{0};
  bool waiting{false};
  bool player{false};
};
struct slide_state {
  bool active{false};
  vec2<int32_t> velocity{};
  int32_t previous_height{0};
  unsigned int difficulty{0};
};
struct walk_contact_result {
  bool blocked{false};
  std::optional<int> building;
};
class walk_contact_world {
public:
  virtual ~walk_contact_world() = default;
  virtual auto volume(vec3<int32_t> const &position, int16_t radius)->bool = 0;
  virtual auto normal(vec3<int32_t> const &position)->std::optional<vec3<int16_t>> = 0;
  virtual void bump(int id) = 0;
  virtual void blast(int id, int16_t damage, vec3<int32_t> const &centre, int16_t radius, int owner) = 0;
  virtual void component(int id, int16_t part, int16_t damage) = 0;
  virtual void shake(int value) = 0;
  virtual void local_sound(int id) = 0;
};
auto vehicle_contact(contact_body const &self, std::span<contact_body const> others,
                     std::function<void(int)> const &bump,
                     std::function<bool(vec3<int32_t> const &, int16_t)> const &volume)->bool;
auto walking_contact(contact_body const &self, std::span<contact_body const> others, slide_state &slide,
                     random_state &random, walk_contact_world &world)->walk_contact_result;
} // namespace earthsiege2

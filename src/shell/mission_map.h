#pragma once
#include "render/framebuffer.h"
#include "resources/mission.h"
#include "resources/resource_store.h"
namespace earthsiege2 {
class shell_mission_map {
  rectangle bounds;
  bitmap relief;
  std::vector<bitmap> icons;
  std::vector<vec2<int32_t>> points;
  std::vector<int16_t> route;
  struct site {
    int type;
    int point;
    int shown;
  };
  std::vector<site> bases;
  std::array<int16_t, 20> squad_refs{};
  std::array<vec2<int32_t>, 20> squad{};
  int squad_count{0};
  int altitude_limit{0};
  int pan_step{20000};
  vec3<int32_t> camera{};
  auto project(vec2<int32_t> const &point) const->vec2<int32_t>;
  auto clamp(vec3<int32_t> value) const->vec3<int32_t>;
  void icon(framebuffer &target, vec2<int32_t> point, int index, uint8_t colour, int world_size,
            int drawn_size, int threshold) const;

public:
  shell_mission_map(resource_store const &resources, mission_script const &script, int squad_count);
  void move(int direction);
  void draw(framebuffer &target) const;
};
} // namespace earthsiege2

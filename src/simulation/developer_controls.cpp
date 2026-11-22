#include "developer_controls.h"
#include <algorithm>
#include <array>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto developer_command(developer_state &s, int key, bool enabled, bool playback, bool recording,
                       std::span<developer_subject> subjects, int player, int viewed)->developer_action {
  bool movement = key == 0x248 || key == 0x250 || key == 0x24b || key == 0x24d;
  bool turning = key == 0x44b || key == 0x44d;
  bool step_size = key >= 0x602 && key <= 0x60a;
  developer_action result;
  result.handled = movement || turning || step_size || key == 0x21f || key == 0x24e ||
                   key == 0x633 || key == 0x634 || key == 0x620 || key == 0x631;
  if(!result.handled) {
    return result;
  }
  if(key == 0x21f) {
    if(enabled || playback || recording) {
      s.frozen = !s.frozen;
    }
    return result;
  }
  if(!enabled) {
    return result;
  }
  if(key == 0x24e) {
    s.step = true;
    s.frozen = false;
    return result;
  }
  if(key == 0x633 || key == 0x634) {
    s.component = int16_t(std::clamp(s.component + (key == 0x633 ? -1 : 1), 0, 29));
    return result;
  }
  if(key == 0x620) {
    result.damaged = viewed;
    result.component = s.component;
    result.amount = 300;
    result.attacker = player;
    return result;
  }
  if(key == 0x631) {
    auto own = std::ranges::find(subjects, player, &developer_subject::id);
    if(own == subjects.end()) {
      return result;
    }
    for(auto const &candidate : subjects) {
      if(candidate.waiting || candidate.destroyed || candidate.side != 1) {
        continue;
      }
      vec3<int32_t> delta{};
      for(size_t i = 0; i < 3; ++i) {
        delta[i] = wrap_long(int64_t(candidate.position[i]) - own->position[i]);
      }
      if(fast_distance(delta) < 100000) {
        result.damaged = candidate.id;
        result.amount = 32000;
        result.attacker = player;
        break;
      }
    }
    return result;
  }
  auto object = std::ranges::find(subjects, viewed, &developer_subject::id);
  if(object == subjects.end() || !object->herc) {
    return result;
  }
  if(step_size) {
    std::array<int16_t, 9> constexpr steps{500, 1000, 1500, 2000, 3000, 4500, 6000, 7500, 9000};
    s.move_step = s.turn_step = steps[key - 0x602];
  } else if(turning) {
    object->angles[2] = wrap_word(object->angles[2] + (key == 0x44b ? s.turn_step : -s.turn_step));
    result.moved = viewed;
  } else if(movement) {
    vec3<int32_t> local{};
    if(key == 0x24b || key == 0x24d) {
      local[0] = key == 0x24b ? -s.move_step : s.move_step;
    } else {
      local[1] = key == 0x248 ? s.move_step : -s.move_step;
    }
    auto frame = rotation_transform(object->angles);
    frame.translation = object->position;
    object->position = transform_point(local, frame);
    result.moved = viewed;
  }
  return result;
}
} // namespace earthsiege2

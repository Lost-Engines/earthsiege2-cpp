#include "footsteps.h"
#include <bit>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
namespace {
auto find_part(model_part const &root, int16_t id)->model_part const * {
  if(root.header.id == id) {
    return &root;
  }
  return std::visit(
      [&](auto const &part)->model_part const * {
        if constexpr(requires { part.children; }) {
          for(auto const &child : part.children) {
            if(auto found = find_part(child, id)) {
              return found;
            }
          }
        }
        return nullptr;
      },
      root.content);
}
} // anonymous namespace
auto model_part_node(model_part const &root, int16_t id)->int16_t {
  auto part = find_part(root, id);
  return part ? part->header.transform : -1;
}
void update_footsteps(footstep_state &s, chassis_profile const &type, model_part const &root,
                      std::span<model_transform const> nodes, animation_state const &animation,
                      vec3<int32_t> const &position, vec3<int16_t> const &angles, vec3<int32_t> const &eye,
                      bool player, int16_t rate, footstep_effects &effects) {
  auto placement = rotation_transform(angles);
  placement.translation = position;
  vec3<int32_t> delta;
  for(size_t i{0}; i < 3; ++i) {
    delta[i] = wrap_long(int64_t(position[i]) - eye[i]);
  }
  bool near = fast_distance(delta) < 15000;
  int gait = animation.request;
  size_t cursor{0};
  for(size_t i{0}; i < s.shadows.size(); ++i) {
    auto &shadow{s.shadows[i]};
    if(!shadow.present) {
      continue;
    }
    auto node = model_part_node(root, std::bit_cast<int8_t>(type.raw.at(117 + i)));
    auto point = node >= 0 ? nodes.at(size_t(node)).translation : vec3<int32_t>{};
    shadow.position = transform_point(point, placement);
    shadow.heading = angles[2];
    shadow.cached = false;
    if(!player && !near) {
      continue;
    }
    if(gait == -1) {
      gait = animation.sequence;
    }
    auto kind = type.raw.at(112 + i);
    if(gait == type.field(68)) {
      if(kind == 2) {
        cursor = 4;
      }
      ++cursor;
      continue;
    }
    if(kind) {
      ++cursor;
      continue;
    }
    int index;
    if(gait == type.field(12) || gait == type.field(122) || gait == type.field(16) || gait == type.field(18)) {
      index = rate > 0 ? 0 : 1;
    } else if(gait == type.field(14)) {
      index = 2;
    } else {
      ++cursor;
      continue;
    }
    bool forward = index != 1;
    auto y = point[1];
    auto arm = type.field(170 + index * 2);
    auto plant = type.field(150 + index * 2);
    auto &latch{s.latches.at(cursor)};
    if(forward ? y > arm : y < arm) {
      latch = 1;
    }
    if(latch && (forward ? y < plant : y > plant)) {
      if(near) {
        effects.sound(29, position);
      }
      if(player) {
        effects.kick();
      }
      latch = 0;
    }
    ++cursor;
  }
}
} // namespace earthsiege2

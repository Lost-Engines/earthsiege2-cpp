#include "tactics.h"
#include "fixed_math.h"
#include "model_math.h"
namespace earthsiege2 {
namespace {
auto offset_point(vec3<int32_t> const &position, int32_t angle, int32_t length)->vec3<int32_t> {
  return {wrap_long(int64_t(position[0]) + wrap_word((int64_t(length) * model_cosine(angle + 16384)) >> 14)),
          wrap_long(int64_t(position[1]) + wrap_word((int64_t(length) * model_cosine(angle)) >> 14)),
          position[2]};
}
auto move_command(tactical_geometry &g, tactical_state &state)->steering_command {
  if(g.range < g.near) {
    g.approach = g.absolute >= 16384 ? 1 : -1;
  } else if(g.range > g.far) {
    g.approach = g.absolute <= 16384 ? 1 : -1;
  }
  g.absolute = angle_magnitude(g.error);
  if(g.approach) {
    state.saved_approach = g.approach;
  }
  return {wrap_word(g.error >> 6), int16_t(g.approach > 0 ? 256 : g.approach < 0 ? -256 : 0), 0};
}
void circle(tactical_unit const &a, tactical_unit const &b, tactical_geometry &g, tactical_state &state,
            int16_t delta) {
  state.breakoff = countdown(state.breakoff, delta);
  if(state.breakoff) {
    g.near = 0;
    g.approach = -1;
    g.error = 0;
    state.square = false;
    state.interval = 4000;
    return;
  }
  state.interval = countdown(state.interval, delta);
  if(!state.interval && a.recent_damage > 100) {
    state.breakoff = 1000;
  }
  if(g.absolute_aspect < (state.square ? 16384 : 24576)) {
    auto point = offset_point(b.position, g.bearing - 32768 + (g.error >= 0 ? 6000 : -6000), 15000);
    g.near = 0;
    g.approach = 1;
    g.error = wrap_word(point_bearing(point, a.position) - a.heading);
    state.square = false;
  } else {
    state.square = true;
    g.approach = static_cast<uint16_t>(a.twist + 2000) < 4000 ? 0 : -1;
    if(!g.approach) {
      state.unused = 0;
    }
  }
}
auto out(combatant const &a)->bool {
  return a.unarmed || a.immobile || a.destroyed;
}
auto ordered(tactical_unit const &a, tactical_unit const &b)->bool {
  return (a.order_kind >= 1 && a.order_kind <= 3 && a.order_target == b.id) ||
         (a.order_kind == 0 && a.order_group == b.group);
}
auto abandon(tactical_unit const &a, tactical_unit const &b)->bool {
  if(a.standing == 4 && a.standing_target != -1) {
    return b.tier > a.required_tier;
  }
  if(ordered(a, b)) {
    return a.side == 0 ? (b.immobile || b.destroyed) : b.destroyed;
  }
  return out(b);
}
} // anonymous namespace
auto combat_geometry(tactical_unit const &a, tactical_unit const &b)->tactical_geometry {
  auto direction = point_bearing(b.position, a.position), error = wrap_word(direction - a.heading);
  // Armed buildings expose their turret angle through the same virtual getter.
  auto aspect = wrap_word(b.twist + direction - 32768 - b.heading);
  return {direction,
          error,
          wrap_word(angle_magnitude(error)),
          aspect,
          wrap_word(angle_magnitude(aspect)),
          combat_distance(a, b),
          0,
          15000,
          30000};
}
auto think_combat(combat_tactic tactic, tactical_unit const &a, tactical_unit const &b, tactical_state &state,
                  int16_t delta)->tactical_decision {
  auto g = combat_geometry(a, b);
  switch(tactic) {
  case combat_tactic::attacking:
    if(g.absolute_aspect < 8000) {
      g.approach = 32768 - g.absolute >= 4000 ? 1 : -1;
      auto side = (g.error < 0) == (g.absolute > 16384) ? 16384 : -16384;
      auto point = offset_point(b.position, b.heading + side, 18000);
      if(g.approach == -1) {
        for(size_t i = 0; i < 3; ++i) {
          point[i] = wrap_long(2 * int64_t(a.position[i]) - point[i]);
      }
        }
      g.error = wrap_word(point_bearing(point, a.position) - a.heading);
    } else {
      g.approach = g.absolute < 8192 ? 0 : -1;
    }
    break;
  case combat_tactic::facing_off:
  case combat_tactic::driving_off:
    g.approach = g.absolute >= 8192 ? -1 : 1;
    g.near = 16000;
    g.far = 35000;
    break;
  case combat_tactic::flanking:
  case combat_tactic::attacking_base:
    if(tactic == combat_tactic::attacking_base && !b.armament) {
      g.aspect = g.absolute_aspect = 32000;
    }
    circle(a, b, g, state, delta);
    if(tactic == combat_tactic::attacking_base) {
      g.near = 25000;
      g.far = -20536;
    }
    break;
  case combat_tactic::attacking_flyer:
    g.approach = g.absolute >= 2000                            ? -1
                 : g.absolute_aspect > 2000 && g.range > 35000 ? 1
                 : g.absolute_aspect > 2000 || g.range > 35000 ? 0
                                                               : -1;
    g.near = 0;
    g.far = 1000000;
    break;
  }
  tactical_decision result;
  result.before = g;
  result.movement = move_command(g, state);
  result.after = g;
  result.aim_aspect = g.aspect;
  return result;
}
auto finish_combat(combat_tactic tactic, tactical_unit &a, tactical_unit const &b, int32_t range)->bool {
  if(tactic == combat_tactic::attacking_flyer && range > 150000) {
    return true;
  }
  bool done;
  if(tactic == combat_tactic::attacking_flyer) {
    done = b.destroyed || out(a);
  } else if(tactic == combat_tactic::attacking_base) {
    done = (((a.standing == 4 && a.standing_target != -1) || ordered(a, b)) ? b.destroyed : out(b)) || out(a);
  } else {
    done = abandon(a, b) || out(a);
  }
  if(done && a.standing == 4 && a.standing_target == b.id) {
    a.standing = 0;
  }
  return done;
}
} // namespace earthsiege2

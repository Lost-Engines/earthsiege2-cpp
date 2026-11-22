#pragma once
#include "simulation/targeting.h"
namespace earthsiege2::fixture {
inline auto combat_unit(binary_reader &f)->combatant {
  combatant a;
  a.id = f.integer<int16_t>();
  a.group = f.integer<int16_t>();
  a.kind = combat_kind(f.integer<int16_t>());
  for(auto &x : a.position) {
    x = f.integer<int32_t>();
  }
  for(auto *x : {&a.heading, &a.twist, &a.side, &a.rating, &a.holders}) {
    *x = f.integer<int16_t>();
  }
  a.target = f.integer<int16_t>();
  auto flags = f.integer<uint32_t>();
  int bit{0};
  for(auto *x : {&a.radar, &a.destroyed, &a.immobile, &a.collapsed, &a.unarmed, &a.invulnerable, &a.player,
                 &a.courtesy, &a.leader_player, &a.descriptor, &a.committed}) {
    *x = (flags >> bit++) & 1;
  }
  a.order_verb = f.integer<int16_t>();
  a.order_kind = f.integer<int16_t>();
  a.order_target = f.integer<int16_t>();
  a.order_group = f.integer<int16_t>();
  a.resolved_order_target = f.integer<int16_t>();
  a.contacts.resize(f.integer<uint8_t>());
  for(auto &x : a.contacts) {
    x = f.integer<int16_t>();
  }
  return a;
}
inline void random_matches(binary_reader &f, random_state const &random) {
  auto const &state{random.snapshot()};
  for(auto x : state.words) {
    if(x != f.integer<uint16_t>()) {
      f.fail("random table");
    }
  }
  if(state.first != f.integer<uint8_t>() || state.second != f.integer<uint8_t>()) {
    f.fail("random cursor");
  }
}
} // namespace earthsiege2::fixture

#include "behaviour.h"
#include <stdexcept>
#include "fixed_math.h"
namespace earthsiege2 {
namespace {
#include "behaviour_tables.inc"
}
auto descriptor(behaviour_family family, int16_t index)->behaviour_descriptor const & {
  return family == behaviour_family::herc ? mech_states.at(index) : flyer_states.at(index);
}
void behaviour::install(behaviour_family kind, int16_t state, uint16_t &jitter) {
  auto const &d = descriptor(kind, state);
  auto keep = retained;
  *this = {};
  retained = keep;
  family = kind;
  index = state;
  jitter = uint16_t(jitter + 13);
  countdown = wrap_long(int64_t(d.dwell) + (jitter & 15));
  first = true;
}
void behaviour::count_tick() {
  if(first) {
    first = false;
  } else {
    counted = true;
    elapsed = wrap_long(int64_t(elapsed) + 1);
  }
}
void tick_behaviour(behaviour &state, bool &suppress, int16_t delta, behaviour_driver &driver) {
  if(state.index < 0) {
    return;
  }
  if(!state.countdown && descriptor(state.family, state.index).reassess) {
    driver.reassess(state);
  }
  if(state.index >= 0 && !(descriptor(state.family, state.index).mask & 1)) {
    state.countdown = countdown_long(state.countdown, delta);
  }
  if(state.index >= 0 && descriptor(state.family, state.index).move) {
    driver.move(state);
  }
  if(!suppress && state.index >= 0 && descriptor(state.family, state.index).think && driver.think(state)) {
    state.countdown = 0;
  }
  suppress = false;
  state.count_tick();
}
auto initial_herc_state(bool player, bool flyer, bool player_led, int16_t standing, int16_t order,
                        int16_t turret_limit)->std::optional<herc_state> {
  if(player) {
    return flyer ? herc_state::player_fly : herc_state::player;
  }
  if(player_led && standing) {
    switch(standing) {
    case 1:
    case 2:
      return herc_state::patrolling;
    case 6:
      return herc_state::guarding;
    default:
      return {};
    }
  }
  switch(order) {
  case 0:
    return herc_state::search_destroy;
  case 1:
    return herc_state::ramming;
  case 2:
    return herc_state::guarding;
  case 3:
    return herc_state::patrolling;
  case 4:
    return herc_state::sleeping;
  case 5:
    return turret_limit > 32000 ? herc_state::bulldog_travel : herc_state::travelling;
  case 6:
    return herc_state::following;
  default:
    return {};
  }
}
auto initial_aircraft_state(int16_t order, bool &out)->std::optional<aircraft_state> {
  switch(order) {
  case 0:
    return aircraft_state::search_destroy;
  case 3:
    return aircraft_state::patrolling;
  case 4:
    out = true;
    return aircraft_state::sleeping;
  case 5:
    out = true;
    return aircraft_state::scouting;
  default:
    return {};
  }
}
} // namespace earthsiege2

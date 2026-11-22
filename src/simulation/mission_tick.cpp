#include "mission_tick.h"
#include <array>
#include <stdexcept>
namespace earthsiege2 {
auto run_mission_tick(mission_tick_state &state, mission_tick_driver &d)->bool {
  int16_t tape_delta = d.input();
  if(state.playback) {
    state.delta = tape_delta;
  }
  if(!state.frozen) {
    for(int index = 0; index < 7; ++index) {
      auto pool = actor_pool(index);
      for(auto object = d.oldest(pool); object; object = d.newer(pool, *object)) {
        if(d.effect(pool, *object)) {
          d.defer_remove(pool, *object);
      }
        }
    }
    for(auto object = d.oldest(actor_pool::structures); object;
        object = d.newer(actor_pool::structures, *object)) {
      if(!d.waiting(d.group_of(actor_pool::structures, *object))) {
        d.structure(*object);
    }
      }
    for(size_t group = 0; group < d.groups(); ++group) {
      if(d.waiting(group)) {
        d.deploy(group);
      } else {
        d.orders(group);
      }
    }
  }
  if(state.step) {
    state.frozen = true;
  }
  state.step = false;
  if(d.player_input(state)) {
    return true;
  }
  if(!state.frozen) {
    d.action_timers();
    d.actions();
  }
  d.view();
  if(!state.frozen) {
    d.detection();
    for(auto object = d.oldest(actor_pool::hercs); object; object = d.newer(actor_pool::hercs, *object)) {
      if(!d.waiting(d.group_of(actor_pool::hercs, *object)) && !d.dead(*object)) {
        d.systems(*object);
    }
      }
  }
  if(d.dead(d.player())) {
    if(!state.frozen && d.death_camera()) {
      d.alert(2);
      return true;
    }
  } else {
    int status = d.status();
    if(status >= 0 && status != 2) {
      int display = status;
      if(status == 3) {
        d.outnumbered_damage();
        if(d.dead(d.player())) {
          display = 18;
        }
      }
      std::array<int, 20> constexpr ending_button{1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1};
      if(size_t(status) >= ending_button.size()) {
        throw std::runtime_error{"unknown mission status"};
      }
      return d.alert(display) == ending_button[status];
    }
  }
  return false;
}
} // namespace earthsiege2

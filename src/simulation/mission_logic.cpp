// Mission counter and objective semantics follow the original x86 and Herculan's MIT research.
#include "mission_logic.h"
#include <algorithm>
#include "simulation/fixed_math.h"
#include "simulation/navigation.h"
namespace earthsiege2 {
void update_mission_counters(std::span<int16_t, 1000> flags, std::span<int16_t const> refs,
                             std::span<int16_t const> ops, counter_source source) {
  for(size_t i{0}; i < std::min(refs.size(), ops.size()); ++i) {
    auto ref = refs[i];
    auto op = ops[i];
    if(ref < 0) {
      continue;
    }
    auto &v{flags.at(ref)};
    if(source == counter_source::out_of_action) {
      if(op == 1) {
        v = 0;
      } else if(op == 2) {
        v = wrap_word(v + 1);
      } else if(op >= 13 && op <= 16) {
        v = op - 12;
      }
    } else {
      if(op == 5) {
        v = 0;
      } else if(op == 6) {
        v = wrap_word(v + 1);
      } else if(source == counter_source::objective) {
        if(op == 4) {
          v = 1;
        } else if(op == 7) {
          v = wrap_word(v - 1);
        }
      }
    }
  }
}
auto activate_mission_action(mission_record const &r, bool &activated, std::span<int16_t, 1000> flags,
                             std::function<void(int)> const &message)->bool {
  if(activated) {
    return false;
  }
  activated = true;
  for(size_t i{0}; i < 10; ++i) {
    if(r.at(10 + i) < 0) {
      continue;
    }
    update_mission_counters(flags, std::span{r}.subspan(10 + i, 1), std::span{r}.subspan(20 + i, 1),
                            counter_source::action);
    if(r.at(35) > 0) {
      message(r[35] - 1);
    }
  }
  return true;
}
auto mission_area_contains(mission_script const &script, mission_record const &r, vec3<int32_t> const &p)
->bool {
  auto a = script.point(r.at(1));
  if(r.at(0) != 0) {
    return fast_distance_2d(wrap_long(int64_t(p[0]) - a[0]), wrap_long(int64_t(p[1]) - a[1])) < r.at(2) * 10;
  }
  auto b = script.point(r.at(2));
  return std::min(a[0], b[0]) < p[0] && p[0] < std::max(a[0], b[0]) && std::min(a[1], b[1]) < p[1] &&
         p[1] < std::max(a[1], b[1]);
}
auto evaluate_mission_objectives(std::span<mission_record const> records, std::span<objective_state> state,
                                 std::span<int16_t, 1000> flags, objective_query const &query, bool clear)
->objective_result {
  objective_result result;
  bool lost{false};
  bool all_met{true};
  bool satisfied{false};
  for(size_t i{0}; i < records.size(); ++i) {
    auto const &r{records[i]};
    auto &s{state.at(i)};
    // Unknown kinds/condition 5 retain the preceding answer in the executable.
    if(r.at(2) >= 0 && r[2] <= 3) {
      if(auto answer = query(r)) {
        satisfied = *answer;
      }
    }
    s.satisfied = satisfied;
    if(r.at(0) == 1) {
      if(!satisfied && all_met) {
        all_met = false;
        result.outstanding = int(i);
      }
    } else if(satisfied) {
      lost = true;
    }
    if(satisfied && !s.counters_applied) {
      s.counters_applied = true;
      update_mission_counters(flags, std::span{r}.subspan(7, 10), std::span{r}.subspan(17, 10),
                              counter_source::objective);
    }
  }
  result.status = lost || all_met ? (clear ? (lost ? 6 : 9) : 10) : (clear ? 5 : 4);
  return result;
}
auto tick_player_objectives(player_objective_state &s, player_objective_input const &in, int16_t step)
->player_objective_result {
  player_objective_result result;
  if(!in.leader) {
    return result;
  }
  auto ground_distance{[&](vec3<int32_t> const &p){
    return fast_distance_2d(wrap_long(int64_t(p[0]) - in.position[0]),
                            wrap_long(int64_t(p[1]) - in.position[1]));
  }};
  if(in.waypoint && !in.closing_route && ground_distance(*in.waypoint) < 10000) {
    result.messages.push_back(0x1d);
    result.advance_route = true;
  }
  if(in.kind == 0 && !s.target_announced && in.selected_order_target) {
    s.target_announced = s.goal_reached = true;
    result.messages.push_back(0x19);
  } else if(in.kind == 5) {
    if(ground_distance(in.goal) < 40000) {
      s.goal_reached = true;
    }
  } else if((in.kind == 3 || in.kind == 7) && s.link_step != 4) {
    bool linked{false};
    if(in.subject && !in.subject_dead && !in.subject_waiting) {
      vec3<int32_t> distance;
      for(size_t i{0}; i < 3; ++i) {
        distance[i] = wrap_long(int64_t((*in.subject)[i]) - in.position[i]);
      }
      auto bearing = point_bearing(*in.subject, in.position);
      linked = fast_distance(distance) < 10000 && uint16_t(bearing - in.heading + in.twist + 8192) < 16384;
    }
    if(linked) {
      s.link_countdown = countdown_long(s.link_countdown, step);
      if(!s.link_countdown) {
        std::array<int32_t, 4> constexpr delays{5000, 5000, -25536, 0};
        s.link_countdown = delays.at(s.link_step);
        result.messages.push_back(0x34 + s.link_step);
        s.datalink_complete = ++s.link_step == 4;
      }
    } else {
      if(s.link_step) {
        result.messages.push_back(0x38);
      }
      s.link_step = 0;
      s.link_countdown = 0;
    }
  }
  return result;
}
} // namespace earthsiege2

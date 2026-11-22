#include "mission_drop_pods.h"
namespace earthsiege2 {
mission_drop_pods::mission_drop_pods(resource_store const &r, mission_scene &scene, mission_combat &combat,
                                     mission_rules &rules, combat_events &events)
    : scene{scene},
      combat{combat},
      rules{rules},
      events{events},
      models{read_model(r.read("dts/meteor.dts"))} {
  frame_count = std::get<shape_part>(models.roots.at(1).content).cell_frame_counts.at(0);
  for(size_t i = slots.size(); i; --i) {
    free.push_back(i - 1);
  }
}
auto mission_drop_pods::launch(size_t group, vec3<int32_t> const &target)->bool {
  if(free.empty()) {
    return false;
  }
  size_t id = free.back();
  free.pop_back();
  slots[id] = drop_pod_entry{launch_drop_pod(target, int(group), scene.random), last, {}, false};
  if(last) {
    slots[*last]->next = id;
  } else {
    first = id;
  }
  last = id;
  return true;
}
auto mission_drop_pods::tick(size_t id, int16_t delta, vec3<int32_t> const &camera)->bool {
  auto &e{slots.at(id).value()};
  return !e.pending && tick_drop_pod(e.state, delta, frame_count, camera, *this);
}
void mission_drop_pods::defer_remove(size_t id) {
  slots.at(id)->pending = true;
}
void mission_drop_pods::flush() {
  for(auto id = first; id;) {
    auto &e{slots[*id].value()};
    auto next = e.next;
    if(e.pending) {
      if(e.previous) {
        slots[*e.previous]->next = e.next;
      } else {
        first = e.next;
      }
      if(e.next) {
        slots[*e.next]->previous = e.previous;
      } else {
        last = e.previous;
      }
      slots[*id].reset();
      free.push_back(*id);
    }
    id = next;
  }
}
auto mission_drop_pods::ground(vec3<int32_t> const &p)->int32_t {
  return scene.ground.height_at(p[0], p[1]);
}
void mission_drop_pods::sound(int id, vec3<int32_t> const &p) {
  events.emit({combat_event_kind::sound, -1, -1, id, p});
}
auto mission_drop_pods::blast(vec3<int32_t> const &p, int radius, int16_t damage)->bool {
  return combat.explosion(p, radius, damage, -1);
}
void mission_drop_pods::release_group(int group, vec3<int32_t> const &p) {
  rules.land_group(group, p);
}
void mission_drop_pods::mark_ground(int shape, vec3<int32_t> const &p) {
  events.emit({combat_event_kind::ground_shape, -1, -1, shape, p});
}
} // namespace earthsiege2

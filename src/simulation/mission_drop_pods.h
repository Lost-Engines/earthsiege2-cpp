#pragma once
#include "simulation/drop_pod.h"
#include "simulation/mission_rules.h"
namespace earthsiege2 {
struct drop_pod_entry {
  drop_pod state;
  std::optional<size_t> previous;
  std::optional<size_t> next;
  bool pending{false};
};
class mission_drop_pods : private drop_pod_world {
  mission_scene &scene;
  mission_combat &combat;
  mission_rules &rules;
  combat_events &events;
  model_resource models;
  std::array<std::optional<drop_pod_entry>, 10> slots;
  std::vector<size_t> free;
  std::optional<size_t> first;
  std::optional<size_t> last;
  uint16_t frame_count{0};
  auto ground(vec3<int32_t> const &p)->int32_t override;
  void sound(int id, vec3<int32_t> const &p) override;
  auto blast(vec3<int32_t> const &p, int radius, int16_t damage)->bool override;
  void release_group(int group, vec3<int32_t> const &p) override;
  void mark_ground(int shape, vec3<int32_t> const &p) override;

public:
  mission_drop_pods(resource_store const &resources, mission_scene &scene, mission_combat &combat,
                    mission_rules &rules, combat_events &events);
  auto launch(size_t group, vec3<int32_t> const &target)->bool;
  auto oldest() const->std::optional<size_t> {
    return first;
  }
  auto newer(size_t id) const->std::optional<size_t> {
    return slots.at(id)->next;
  }
  auto entry(size_t id) const->drop_pod_entry const & {
    return slots.at(id).value();
  }
  auto shape(size_t id) const->model_part const & {
    return models.roots.at(entry(id).state.landed ? 1 : 0);
  }
  auto tick(size_t id, int16_t delta, vec3<int32_t> const &camera)->bool;
  void defer_remove(size_t id);
  void flush();
};
} // namespace earthsiege2

#pragma once
#include <variant>
#include "simulation/beams.h"
#include "simulation/mission_combat.h"
namespace earthsiege2 {
using ordnance_state = std::variant<bullet_state, rocket_state, beam_tracer>;
struct ordnance_entry {
  ordnance_state state;
  size_t serial{0};
  std::optional<size_t> previous;
  std::optional<size_t> next;
  bool pending{false};
  // The original shared pool retains this latch through bullet/beam reuse.
  int16_t rocket_beep{0};
};
// Projectiles and beam segments share one creation-order pool. Finished entries
// remain allocated until the frame flush; newly fired rounds first move next tick.
class mission_ordnance {
  struct callbacks;
  mission_scene &scene;
  mission_combat &combat;
  combat_events &events;
  std::vector<std::unique_ptr<ordnance_entry>> slots;
  std::vector<size_t> free;
  std::optional<size_t> first;
  std::optional<size_t> last;
  size_t sequence{0};
  int source{-1};
  std::vector<bullet_type> bullets;
  std::vector<rocket_type> rockets;
  std::vector<beam_type> beams;
  model_resource bullet_models;
  model_resource rocket_models;
  std::optional<size_t> player_missile;
  auto allocate(ordnance_state state)->size_t;
  auto counts(bool rocket, int16_t subtype) const->std::span<int16_t const>;
  void sound(int id, vec3<int32_t> const &p);

public:
  bool missile_strike{false};
  bool trigger_latched{false};
  void release_camera() {
    player_missile.reset();
  }
  auto missile_live() const->bool {
    return player_missile && !slots.at(*player_missile)->pending &&
           std::holds_alternative<rocket_state>(slots.at(*player_missile)->state);
  }
  mission_ordnance(resource_store const &resources, mission_scene &scene, mission_combat &combat,
                   combat_events &events);
  auto oldest() const->std::optional<size_t> {
    return first;
  }
  auto newer(size_t id) const->std::optional<size_t> {
    return slots.at(id)->next;
  }
  auto entry(size_t id) const->ordnance_entry const & {
    return *slots.at(id);
  }
  auto entries() const->std::vector<size_t>;
  auto active_count() const->size_t;
  void fire(std::span<shot_request const> requests);
  auto tick(size_t id, int16_t delta, int difficulty, rocket_input &input, vec3<int32_t> const &camera)
->bool;
  void defer_remove(size_t id);
  void flush();
  auto missile() const->std::optional<size_t> {
    return player_missile;
  }
  auto shape(ordnance_entry const &e) const->model_part const &;
  auto beam(int16_t subtype) const->beam_type const & {
    return beams.at(subtype);
  }
};
} // namespace earthsiege2

#pragma once
#include <map>
#include "simulation/effect_motion.h"
#include "simulation/effect_pool.h"
#include "simulation/mission_combat.h"
#include "simulation/mission_tick.h"
namespace earthsiege2 {
struct effect_visual {
  model_part const *shape{nullptr};
  std::string bank;
  model_transform placement;
  int sequence{-1};
  int frame{0};
  int pool{0};
  int tag{0};
  int detail_bias{0};
  std::optional<size_t> owner;
  bool hidden{false};
};
struct ground_shape_state {
  int shape{0};
  vec3<int32_t> position{0, 0, -100000};
  vec3<int16_t> angles{};
  std::optional<size_t> actor;
  size_t shadow{0};
};
class mission_effects {
  struct database {
    std::vector<debris_group> groups;
    model_resource models;
  };
  struct debris_entry {
    debris_state state;
    model_part const *shape{nullptr};
    database const *alternate{nullptr};
    std::string bank;
    std::string alternate_bank;
    int detail_bias{0};
  };
  struct explosion_entry {
    explosion_state state;
    int type{0};
    int owner{-1};
    int light{-1};
    vec3<int32_t> position{};
  };
  struct fire_entry {
    fire_state state;
    int owner{-1};
    int shape{0};
    int part{-1};
    int tag{4};
    std::optional<vec3<int16_t>> local;
  };
  struct debris_callbacks;
  resource_store const &resources;
  mission_scene &scene;
  mission_combat &combat;
  combat_events &events;
  bool moon{false};
  int detail{2};
  int weapon_detail_bias{0};
  int16_t delta{81};
  vec3<int32_t> camera{};
  int32_t closest_fire{INT32_MAX};
  uint64_t light_serial{0};
  explosion_catalog explosions;
  model_resource explosion_models;
  model_resource fire_models;
  model_resource weapon_models;
  std::vector<uint8_t> fire_banks;
  std::map<std::string, database, std::less<>> databases;
  effect_pool<ground_shape_state, 150> ground_pool;
  effect_pool<explosion_entry, 40> explosion_pool;
  effect_pool<debris_entry, 150> debris_pool;
  effect_pool<fire_entry, 10> fire_pool;
  std::array<std::optional<effect_light_source>, 3> light_slots;
  auto load_database(std::string const &name)->database const &;
  auto owner_database(int actor)->std::pair<database const *, std::string>;
  void throw_group(int group, model_transform const &frame, database const *alternate,
                   std::string const &bank, debris_launch const &launch);
  void throw_weapon(combat_event const &event);
  void create_fire(combat_event const &event);
  void remove_fire(size_t id);
  auto update_fire(fire_entry &entry)->bool;
  void sound(combat_event_kind kind, int id, vec3<int32_t> const &point = {});

public:
  mission_effects(resource_store const &resources, mission_scene &scene, mission_combat &combat,
                  combat_events &events, bool moon);
  std::function<vec3<int32_t>(size_t)> carrier_velocity;
  void context(int16_t step, vec3<int32_t> const &eye, int effects_detail = 2, int herc_detail = 4);
  void handle(combat_event const &event);
  auto available() const->bool {
    return explosion_pool.available();
  }
  auto oldest(actor_pool pool) const->std::optional<size_t>;
  auto newer(actor_pool pool, size_t id) const->std::optional<size_t>;
  auto tick(actor_pool pool, size_t id)->bool;
  void defer_remove(actor_pool pool, size_t id);
  void flush();
  void impact(int type, vec3<int32_t> const &point, int owner = -1, bool play_sound = true);
  auto visuals() const->std::vector<effect_visual>;
  auto ground_shapes()->std::vector<ground_shape_state *>;
  auto lights() const->std::vector<effect_light_source>;
  struct debris_snapshot {
    debris_state state;
    bool pending{false};
  };
  auto debris() const->std::vector<debris_snapshot>;
  struct effect_snapshot {
    int pool{0};
    int type{0};
    int owner{-1};
    int tag{0};
    int frame{0};
    int timer{0};
    int loops{0};
    int radius{0};
    vec3<int32_t> position{};
    bool pending{false};
  };
  auto snapshots() const->std::vector<effect_snapshot>;

};
} // namespace earthsiege2

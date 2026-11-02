#pragma once
#include <map>
#include "resources/mission.h"
#include "resources/resource_store.h"
#include "resources/squad.h"
#include "resources/structures.h"
#include "simulation/terrain.h"

namespace earthsiege2 {

enum class actor_kind : int16_t { herc, flyer, structure };

struct scene_actor {
  actor_kind kind{};
  int16_t type{}, group{}, slot{}, roster{}, side{}, condition{}, heading{};
  int16_t pitch{}, roll{};
  bool waiting{}, destroyed{};
  int16_t destruction_stages{};
  vec3<int32_t> position{};
  std::vector<int16_t> memberships;
  std::string model, bank;
  int16_t root{}, radius{}, ride{};
  std::vector<loadout_slot> weapons;
  std::vector<vec2<int16_t>> cells;
};

struct scene_group {
  actor_kind kind{};
  int16_t side{}, formation{}, route{-1}, deployment{-1}, heading{};
  vec3<int32_t> position{}, source_position{};
  std::array<int16_t, 10> orders{};
  std::vector<size_t> actors;
};

struct mission_scene {
  terrain ground;
  int world{}, zone{};
  std::vector<scene_actor> actors;
  std::vector<scene_group> groups;
  random_state random;
};

// Global target/collision list: authored HERCs, squad, flyers, then structures.
auto mission_object_order(mission_scene const &scene) -> std::vector<size_t>;

class scene_loader {
  resource_store const &resources;
  material_table materials;
  std::vector<base_formation> base_formations;
  std::vector<std::vector<vec3<int32_t>>> herc_formations, flyer_formations;
  std::vector<structure_type> structures;
  std::vector<std::string> chassis, flyers;
  std::map<std::string, model_resource, std::less<>> models;
  auto shape(std::string const &key, size_t root)->model_part const &;
  void identify(scene_actor &actor);

public:
  explicit scene_loader(resource_store const &resources);
  auto load(mission_script const &script, std::span<squad_member const> players = {})->mission_scene;
};

} // namespace earthsiege2

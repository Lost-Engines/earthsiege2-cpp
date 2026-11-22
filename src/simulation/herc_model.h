#pragma once
#include <memory>
#include <optional>
#include "render/model_renderer.h"
#include "resources/herc.h"
#include "resources/resource_store.h"

namespace earthsiege2 {

class herc_model {
  struct mounted_shape {
    int16_t part{0};
    size_t slot{0};
    bool visible{true};
    std::unique_ptr<model_part> shape;
    std::vector<uint16_t> cells;
  };
  model_resource geometry;
  chassis_profile profile_data;
  std::vector<hardpoint> mounts;
  std::vector<weapon_template> templates;
  std::vector<uint8_t> weapon_bytes;
  model_instance pose_state;
  texture_atlas atlas;
  std::vector<bitmap> body_images;
  std::vector<bitmap> weapon_images;
  std::vector<texture_descriptor> body_descriptors;
  std::vector<texture_descriptor> weapon_descriptors;
  std::vector<mounted_shape> fitted;

public:
  herc_model(resource_store const &resources, std::string const &stem, std::string const &bank);
  void equip(std::span<loadout_slot const> slots);
  void weapon_cell(size_t slot, uint16_t frame, bool visible = true);
  auto root() const->model_part const &;
  auto profile() const->chassis_profile const &;
  auto instance()->model_instance &;
  auto animation() const->animation_list const &;
  auto radius() const->int16_t;
  auto centre() const->vec3<int16_t>;
  auto camera_node() const->std::optional<model_transform>;
  auto draw(model_renderer &renderer, framebuffer &target, model_transform const &placement,
            model_view const &view, model_environment const &environment,
            model_textures body = {}, model_textures weapons = {})->unsigned int;
};

} // namespace earthsiege2

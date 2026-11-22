#include "herc_model.h"
#include <algorithm>
#include <map>
#include <stdexcept>
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"

namespace earthsiege2 {
namespace {

template <typename Part, typename Function> void walk(Part &part, Function const &function) {
  function(part);
  std::visit(
      [&](auto &value){
        if constexpr(requires { value.children; }) {
          for(auto &child : value.children) {
            walk(child, function);
          }
        }
      },
      part.content);
}

auto find(model_part const &root, int id)->model_part const * {
  model_part const *result{nullptr};
  walk(root, [&](model_part const &part){
    if(!result && part.header.id == id) {
      result = &part;
    }
  });
  return result;
}

void remap_details(model_resource &resource, std::span<int8_t const> ids) {
  std::map<int16_t, int16_t> reference;
  for(auto id : ids) {
    if(auto const *part{find(resource.roots[0], id)}) {
      reference[id] = part->header.transform;
    }
  }
  for(size_t root{1}; root < resource.roots.size(); ++root) {
    std::map<int16_t, int16_t> mapping;
    walk(resource.roots[root], [&](model_part const &part){
      auto const ref{reference.find(part.header.id)};
      if(ref != reference.end() && part.header.transform >= 0) {
        mapping[part.header.transform] = ref->second;
      }
    });
    walk(resource.roots[root], [&](model_part &part){
      if(std::holds_alternative<model_mesh>(part.content) ||
         std::holds_alternative<cell_part>(part.content)) {
        auto &node{part.header.transform};
        if(node >= 0) {
          node = mapping.contains(node) ? mapping.at(node) : -1;
        }
      }
      if(auto *bsp{std::get_if<bsp_part>(&part.content)}) {
        for(auto &node : bsp->nodes) {
          if(node.transform > 0 && mapping.contains(node.transform) && mapping.at(node.transform) >= 0) {
            node.transform = mapping.at(node.transform);
          }
        }
      }
    });
  }
}

void translate_weapon(model_part &shape, vec3<int16_t> const &offset) {
  walk(shape, [&](model_part &part){
    auto *mesh{std::get_if<model_mesh>(&part.content)};
    if(!mesh) {
      return;
    }
    std::vector<bool> moved(mesh->points.size());
    for(auto const &p : mesh->polygons) {
      if(p.kind != model_kind::helper_polygon && p.kind != model_kind::solid_polygon &&
         p.kind != model_kind::shaded_polygon && p.kind != model_kind::gouraud_polygon &&
         p.kind != model_kind::textured_polygon) {
        continue;
      }
      moved.at(p.centre) = true;
      for(unsigned int i{0}; i < p.vertex_count; ++i) {
        moved.at(mesh->indices.at(p.vertex_list + i)) = true;
      }
    }
    for(size_t i{0}; i < moved.size(); ++i) {
      if(moved[i]) {
        for(size_t axis{0}; axis < 3; ++axis) {
          mesh->points[i][axis] = wrap_word(mesh->points[i][axis] + offset[axis]);
        }
      }
    }
  });
}

void stamp_weapon(model_part &shape, int16_t node) {
  walk(shape, [&](model_part &part){
    if(part.kind == model_kind::group || part.kind == model_kind::cell_animation) {
      part.header.transform = node;
    }
    if(auto *bsp{std::get_if<bsp_part>(&part.content)}) {
      for(auto &plane : bsp->nodes) {
        plane.transform = node;
      }
    }
  });
}

} // anonymous namespace

herc_model::herc_model(resource_store const &resources, std::string const &stem, std::string const &bank)
    : geometry{read_model(resources.read("dts/" + stem + ".dts"))},
      profile_data{read_chassis_profile(resources.read("dat/" + stem + ".dat"))},
      mounts{read_hardpoints(resources.read("gl/" + stem + ".gl"))},
      templates{read_weapon_templates(resources.read("dat/weapons.dat"))},
      weapon_bytes{std::from_range, resources.read("dts/mechwpns.dts")},
      pose_state{std::get<shape_part>(geometry.roots.at(0).content)},
      body_images{read_bitmaps(resources.read(bank))},
      weapon_images{read_bitmaps(resources.read("dba/wpntex.dba"))} {
  remap_details(geometry, profile_data.lod_parts);
  body_descriptors = atlas.add(body_images);
  weapon_descriptors = atlas.add(weapon_images);
  equip({});
}

void herc_model::equip(std::span<loadout_slot const> slots) {
  fitted.clear();
  for(auto const &mount : mounts) {
    if(mount.mounting >= 4) {
      continue;
    }
    mounted_shape fitted_mount;
    fitted_mount.part = mount.part;
    fitted_mount.slot = mount.slot;
    auto const slot{std::ranges::find(slots, mount.slot, &loadout_slot::slot)};
    if(slot != slots.end() && slot->weapon) {
      auto const &type{templates.at(slot->weapon)};
      auto weapon{read_model(weapon_bytes)};
      fitted_mount.shape =
          std::make_unique<model_part>(std::move(weapon.roots.at(type.models.at(mount.mounting))));
      auto offset{mount.offset};
      if(mount.mounting < 2) {
        offset[2] = wrap_word(offset[2] + (mount.mounting == 0 ? 1 : -1) * type.side[2]);
      } else {
        offset[0] = wrap_word(offset[0] + (mount.mounting == 2 ? -1 : 1) * type.side[0]);
      }
      translate_weapon(*fitted_mount.shape, offset);
      auto const *part{find(geometry.roots[0], mount.part)};
      if(!part) {
        throw std::runtime_error{"equipped hardpoint is absent from the finest model"};
      }
      stamp_weapon(*fitted_mount.shape, part->header.transform);
      fitted_mount.cells.resize(std::get<shape_part>(fitted_mount.shape->content).cell_frame_counts.size());
    }
    fitted.push_back(std::move(fitted_mount));
  }
}

void herc_model::weapon_cell(size_t slot, uint16_t frame, bool visible) {
  auto it = std::ranges::find(fitted, slot, &mounted_shape::slot);
  if(it != fitted.end()) {
    it->visible = visible;
    if(!it->cells.empty()) {
      it->cells[0] = frame;
    }
  }
}

auto herc_model::root() const->model_part const & {
  return geometry.roots.at(0);
}
auto herc_model::profile() const->chassis_profile const & {
  return profile_data;
}
auto herc_model::instance()->model_instance & {
  return pose_state;
}
auto herc_model::animation() const->animation_list const & {
  return *std::get<shape_part>(geometry.roots[0].content).animation;
}
auto herc_model::radius() const->int16_t {
  return geometry.roots[0].header.radius;
}
auto herc_model::centre() const->vec3<int16_t> {
  return geometry.roots[0].header.centre;
}

auto herc_model::camera_node() const->std::optional<model_transform> {
  auto const *part{find(geometry.roots[0], profile_data.field(10))};
  if(!part || part->header.transform < 0) {
    return {};
  }
  return pose_state.transforms()[part->header.transform];
}

auto herc_model::draw(model_renderer &renderer, framebuffer &target, model_transform const &placement,
                      model_view const &view, model_environment const &environment,
                      model_textures body, model_textures weapons)->unsigned int {
  model_detail detail{view.actor_detail};
  detail.projection_shift = view.projection.perspective_shift;
  auto const eye{inverse_transform(compose_transforms(placement, view.camera)).translation};
  std::array<int32_t, 7> const thresholds{75, 60, 45, 25, 18, 12, 6};
  auto const root{actor_detail_index(geometry.roots.size(), thresholds, radius(), eye, detail)};
  auto const textures = body.atlas ? body : model_textures{&atlas, body_descriptors, body_images};
  auto const weapon_textures = weapons.atlas ? weapons : model_textures{&atlas, weapon_descriptors, weapon_images};
  std::vector<model_attachment> attachments;
  for(auto const &mount : fitted) {
    attachments.push_back(
        {mount.part, mount.visible ? mount.shape.get() : nullptr, weapon_textures, mount.cells});
  }
  renderer.draw(target, geometry.roots[root], pose_state, placement, view, environment, textures,
                attachments);
  return root;
}

} // namespace earthsiege2

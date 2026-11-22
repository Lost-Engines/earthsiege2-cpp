#pragma once
#include <map>
#include "render/model_renderer.h"
#include "resources/resource_store.h"

namespace earthsiege2 {

// Mission resources share pages in their original startup loading order.
class scene_textures {
  struct bank {
    std::vector<bitmap> images;
    std::vector<texture_descriptor> descriptors;
    texture_atlas isolated;
    bool shared{false};
  };
  resource_store const &resources;
  texture_atlas atlas;
  std::map<std::string, bank, std::less<>> banks;
  void add(std::string const &name);

public:
  scene_textures(resource_store const &resources, std::string const &terrain);
  auto get(std::string const &name)->model_textures;
  auto pages() const->texture_atlas const & {
    return atlas;
  }
};

} // namespace earthsiege2

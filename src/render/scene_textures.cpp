#include "scene_textures.h"
#include <algorithm>
#include <cctype>

namespace earthsiege2 {
namespace {
auto key(std::string name)->std::string {
  std::ranges::transform(name, name.begin(), [](unsigned char c){ return char(std::tolower(c)); });
  return name;
}
}

scene_textures::scene_textures(resource_store const &r, std::string const &terrain) : resources{r} {
  // Base_LoadResources, projectile banks, weapon models, all seven HERC
  // groups, World_LoadTheater, then the ground-shape bank. Unused banks still
  // occupy space, and later banks fill holes in earlier pages.
  for(auto name : {"basetex", "vehtex", "bullets", "beamtex", "wpntex", "light", "medium",
                   "heavy", "enemy", "apocatex", "razortex", "newhercs"}) {
    add("dba/" + std::string{name} + ".dba");
  }
  add("dba/" + terrain + ".dba");
  add("dba/flat2.dba");
}
void scene_textures::add(std::string const &name) {
  auto &b = banks[key(name)];
  b.images = read_bitmaps(resources.read(name));
  b.descriptors = atlas.add(b.images);
  b.shared = true;
}
auto scene_textures::get(std::string const &name)->model_textures {
  if(name.empty()) return {};
  auto [it, inserted] = banks.try_emplace(key(name));
  auto &b = it->second;
  if(inserted) {
    // Raw billboard banks do not join the original polygon atlas. Keep
    // their fallback descriptors separate so effects cannot repack it.
    b.images = read_bitmaps(resources.read(name));
    b.descriptors = b.isolated.add(b.images);
  }
  return {b.shared ? &atlas : &b.isolated, b.descriptors, b.images};
}
} // namespace earthsiege2

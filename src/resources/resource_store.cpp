#include "resource_store.h"
#include <algorithm>
#include <stdexcept>

namespace earthsiege2 {

resource_store::resource_store(std::filesystem::path const &root) {
  /// Build separate simulator and shell namespaces using the original archive mask and priority.
  auto path{root};
  if(std::filesystem::is_directory(root / "VOL")) path /= "VOL";
  else if(std::filesystem::is_directory(root / "vol")) path /= "vol";
  std::vector<std::filesystem::path> files;
  for(auto const &entry : std::filesystem::directory_iterator{path}) {
    if(entry.is_regular_file() && normalise_path(entry.path().extension().string()) == ".vol") files.push_back(entry.path());
  }
  std::ranges::sort(files);
  if(files.empty()) throw std::runtime_error{"no VOL archives found in " + path.string()};
  for(auto const &file : files) {
    auto volume{std::make_unique<archive>(file)};
    for(auto const target : {program::simulator, program::shell}) {
      if(!(volume->programs() & static_cast<uint32_t>(target))) continue;
      auto &catalogue{target == program::simulator ? simulator : shell};
      for(auto const &[name, entry] : volume->entries()) {
        resource_reference const next{volume.get(), &entry, file.filename().string()};
        auto const found{catalogue.find(name)};
        if(found == catalogue.end()) catalogue.emplace(name, next);
        else if(volume->priority() > found->second.volume->priority()) found->second = next;
        else if(volume->priority() == found->second.volume->priority()) {
          auto const &old{found->second};
          if(!std::ranges::equal(volume->read(entry), old.volume->read(*old.entry))) {
            throw std::runtime_error{"conflicting same-priority resource: " + name + " in " + next.archive_name + " and " + old.archive_name};
          }
        }
      }
    }
    volumes.push_back(std::move(volume));
  }
}

auto resource_store::entries(program target) const->std::map<std::string, resource_reference, std::less<>> const & {
  return target == program::simulator ? simulator : shell;
}

auto resource_store::find(std::string_view name, program target) const->resource_reference const * {
  auto const &catalogue{entries(target)};
  auto const found{catalogue.find(normalise_path(name))};
  return found == catalogue.end() ? nullptr : &found->second;
}

auto resource_store::read(std::string_view name, program target) const->bytes {
  auto const *resource{find(name, target)};
  if(!resource) throw std::runtime_error{"missing resource: " + std::string{name}};
  return resource->volume->read(*resource->entry);
}

} // namespace earthsiege2

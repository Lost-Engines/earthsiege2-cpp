#pragma once
#include "resources/strings.h"
#include "simulation/model_math.h"
#include "simulation/random_state.h"
#include <optional>
namespace earthsiege2 {
struct catalog_sample {
  std::string name;
  int loops{1}, volume{100}, minimum{5}, maximum{100}, variations{1};
  bool preload{};
};
enum class sound_operation { volume, pan, play };
struct sound_request {
  sound_operation operation{};
  int id{}, value{};
};
class sound_catalog {
  std::vector<catalog_sample> rows;

public:
  bool music{true}, effects{true};
  int category_volume{100};
  explicit sound_catalog(std::span<attributed_string const> strings);
  auto size() const -> size_t {
    return rows.size();
  }
  auto at(int id) const -> catalog_sample const & {
    return rows.at(size_t(id));
  }
  auto enabled(int id) const -> bool {
    return id < 10 ? music : effects;
  }
  auto volume(int id) const -> int;
  auto place(int id, vec3<int32_t> const &point, std::vector<sound_request> &output) const -> bool;
  auto play(int id, std::optional<vec3<int32_t>> const &point, random_state &random) const
      -> std::vector<sound_request>;
};
} // namespace earthsiege2

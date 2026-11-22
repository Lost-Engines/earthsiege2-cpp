#pragma once
#include <optional>
#include "resources/strings.h"
#include "simulation/model_math.h"
#include "simulation/random_state.h"
namespace earthsiege2 {
struct catalog_sample {
  std::string name;
  int loops{1};
  int volume{100};
  int minimum{5};
  int maximum{100};
  int variations{1};
  bool preload{false};
};
enum class sound_operation {
  volume,
  pan,
  play
};
struct sound_request {
  sound_operation operation{};
  int id{0};
  int value{0};
};
class sound_catalog {
  std::vector<catalog_sample> rows;

public:
  bool music{true};
  bool effects{true};
  int category_volume{100};
  explicit sound_catalog(std::span<attributed_string const> strings);
  auto size() const->size_t {
    return rows.size();
  }
  auto at(int id) const->catalog_sample const & {
    return rows.at(size_t(id));
  }
  auto enabled(int id) const->bool {
    return id < 10 ? music : effects;
  }
  auto volume(int id) const->int;
  auto place(int id, vec3<int32_t> const &point, std::vector<sound_request> &output) const->bool;
  auto play(int id, std::optional<vec3<int32_t>> const &point, random_state &random) const
->std::vector<sound_request>;
};
} // namespace earthsiege2

#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "resources/binary_reader.h"
#include "resources/model.h"
#include "simulation/random_state.h"

namespace earthsiege2 {

using mission_record = std::vector<int16_t>;
using mission_table = std::vector<mission_record>;

enum class mission_block : size_t {
  points,
  headings,
  routes,
  areas,
  actions,
  timers,
  hercs,
  flyers,
  bases,
  orders,
  groups,
  objectives,
  objective_text,
};

struct mission_source {
  std::array<mission_table, 17> tables;
};

struct mission_script {
  std::array<int16_t, 10> header{};
  std::array<mission_table, 13> tables;
  std::vector<uint8_t> trailing_data;
  auto table(mission_block block) const->mission_table const &;
  auto point(size_t index) const->vec3<int32_t>;
};

struct mission_compile_state {
  std::array<int16_t, 1000> flags{};
  std::array<int16_t, 30> clear_list{};
  random_state random;
};

struct mission_compilation {
  mission_script script;
  std::vector<std::string> text;
  std::optional<mission_record> text_package;
  mission_table conditions;
};

struct mission_debrief {
  std::array<int16_t, 30> lines{};
  int16_t movie{-1};
  std::vector<std::string> text;
};

auto read_mission_source(bytes data)->mission_source;
auto read_mission_script(bytes data)->mission_script;
auto write_mission_script(mission_script const &script)->std::vector<uint8_t>;
auto read_mission_text(bytes data)->std::vector<std::string>;
auto write_mission_text(std::vector<std::string> const &strings)->std::vector<uint8_t>;
auto compile_mission(mission_source const &source, bytes text, mission_compile_state &state)->mission_compilation;
auto compile_debrief(mission_source const &source, bytes text, mission_compile_state &state)->std::optional<mission_debrief>;

} // namespace earthsiege2

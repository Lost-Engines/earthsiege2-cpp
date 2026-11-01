#pragma once
#include "resources/herc.h"

namespace earthsiege2 {

struct squad_member {
  int16_t pilot{}, skill{}, chassis{};
  std::vector<int16_t> weapons, ammunition;
  int16_t retained{};
  std::array<int16_t, 33> condition{};
};

struct squad_data {
  int16_t player{};
  std::vector<squad_member> members;
  std::vector<uint8_t> unlocked;
};

auto read_squad(bytes data)->squad_data;
auto write_squad(squad_data const &squad)->std::vector<uint8_t>;

} // namespace earthsiege2

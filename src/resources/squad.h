#pragma once
#include "resources/herc.h"

namespace earthsiege2 {

struct squad_member {
  int16_t pilot{0};
  int16_t skill{0};
  int16_t chassis{0};
  std::vector<int16_t> weapons;
  std::vector<int16_t> ammunition;
  int16_t retained{0};
  std::array<int16_t, 33> condition{};
};

struct squad_data {
  int16_t player{0};
  std::vector<squad_member> members;
  std::vector<uint8_t> unlocked;
};

auto read_squad(bytes data)->squad_data;
auto write_squad(squad_data const &squad)->std::vector<uint8_t>;

} // namespace earthsiege2

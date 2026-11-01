#pragma once
#include "resources/herc.h"
namespace earthsiege2 {
struct damage_table {
  std::vector<int16_t> internals;
  std::vector<damage_piece> pieces;
};
auto read_damage_table(bytes source) -> damage_table;
} // namespace earthsiege2

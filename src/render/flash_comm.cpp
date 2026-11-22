#include "flash_comm.h"
namespace earthsiege2 {
auto flash_comm::verb(int index) const->int {
  return index + ((flags.at(index) & 2) ? 3 : 0);
}
void flash_comm::transmitted(bool accepted) {
  if(accepted && row >= 4 && row <= 5) {
    flags[row] ^= 2;
  }
}
void flash_comm::step(int direction) {
  for(int i{0}; i < 6; ++i) {
    selected = (selected + (direction < 0 ? 5 : 1)) % 6;
    if(!(flags[selected] & 1)) {
      break;
    }
  }
}
auto flash_comm::hit(int x, int y)->int {
  if(x < 6 || x > 190) {
    return -1;
  }
  for(int i{0}; i < 6; ++i) {
    if(y >= 28 + i * 14 && y <= 42 + i * 14) {
      return i;
    }
  }
  return -1;
}
auto flash_comm::paint(std::span<attributed_string const> orders, bool pressed)
->std::vector<std::vector<int32_t>> {
  row = selected;
  std::vector<std::vector<int32_t>> commands{{0, 17, 6, 28, 190, 114}};
  for(int i{0}; i < 6; ++i) {
    int v = verb(i);
    int face = (flags[i] & 1) ? 4 : i == row ? 2 : 1;
    commands.push_back({1, i, face, v, orders[v].attributes.empty() ? 0 : orders[v].attributes[0]});
  }
  commands.push_back({2, 11 + int(pressed), 6, 28 + row * 14});
  return commands;
}
} // namespace earthsiege2

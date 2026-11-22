#pragma once
#include <span>
namespace earthsiege2 {
struct chain_mount {
  bool selectable{false};
  bool linked{false};
  bool member{false};
  int partner{0};
};
auto step_fire_chain(std::span<chain_mount const> mounts, int selection, int direction)->int;
} // namespace earthsiege2

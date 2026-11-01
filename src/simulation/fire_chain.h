#pragma once
#include <span>
namespace earthsiege2 {
struct chain_mount {
  bool selectable{}, linked{}, member{};
  int partner{};
};
auto step_fire_chain(std::span<chain_mount const> mounts, int selection, int direction) -> int;
} // namespace earthsiege2

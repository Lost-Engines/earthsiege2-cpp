#include "fire_chain.h"
namespace earthsiege2 {
auto step_fire_chain(std::span<chain_mount const> mounts, int selection, int direction)->int {
  if(selection < 0 || mounts.empty()) {
    return selection;
  }
  int at = selection;
  for(size_t i = 0; i < mounts.size(); ++i) {
    at += (direction < 0 ? -1 : 1);
    if(at < 0) {
      at = int(mounts.size()) - 1;
    }
    if(at >= int(mounts.size())) {
      at = 0;
    }
    auto const &m = mounts[at];
    if(m.selectable && (!m.linked || m.partner > 0) && m.member) {
      break;
    }
  }
  if(at != selection && mounts[at].linked && mounts[at].partner < 0) {
    at += mounts[at].partner;
  }
  return at;
}
} // namespace earthsiege2

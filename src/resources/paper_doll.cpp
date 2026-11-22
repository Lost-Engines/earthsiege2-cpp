#include "paper_doll.h"
namespace earthsiege2 {
auto read_paper_doll(bytes source)->paper_doll {
  binary_reader r{source, "PDG"};
  auto word = [&]{ return r.integer<int32_t>(); };
  auto count = [&](size_t minimum){
    auto n = r.integer<uint32_t>();
    if(n > r.remaining() / minimum) {
      r.fail("invalid diagram count");
    }
    return n;
  };
  paper_doll result;
  result.views.resize(count(20));
  for(auto &v : result.views) {
    v.origin = {word(), word()};
    v.size = {word(), word()};
    v.regions.resize(count(28));
    for(auto &p : v.regions) {
      p = {word(), word(), word(), word(), word(), word(), word()};
    }
  }
  result.mounts.resize(count(20));
  for(auto &p : result.mounts) {
    p = {word(), word(), word(), word(), word()};
  }
  r.require_end();
  return result;
}
} // namespace earthsiege2

#pragma once
#include "resources/binary_reader.h"
namespace earthsiege2 {
// Original signed frame/delay pairs. Each slot owns its timer so overlapping
// replies cannot overwrite another speaker's event in the retail global queue.
class speech_timeline {
  std::vector<uint8_t> script;
  void advance(uint32_t now);

public:
  uint32_t deadline{0};
  int frame{-1};
  size_t cursor{0};
  void start(bytes const &source, uint32_t now);
  void service(uint32_t now);
};
} // namespace earthsiege2

#pragma once
#include <algorithm>
#include <cstdint>
namespace earthsiege2 {
// DBSIM v1.1 0x467828 and 0x4678c0. Each pass consumes the whole interval,
// even when several minimum frame periods have elapsed.
class mission_clock {
  uint64_t start;
  uint64_t last;
public:
  explicit mission_clock(uint64_t now) : start{now}, last{now} {}
  auto presentation(uint64_t now) const->uint32_t {
    return uint32_t(now - start) >> 4;
  }
  auto advance(uint64_t now)->int16_t {
    auto elapsed = now - last;
    if(elapsed < 40) {
      return 0;
    }
    last = now;
    // Both the argument and the quotient pass through signed 16-bit registers.
    auto scaled = int16_t(int16_t(elapsed) * 256 / 125);
    return std::clamp<int16_t>(scaled, 64, 450);
  }
};
// TAP deltas are in 1/2048 s. Round the accumulated time just once per
// deadline. The caller only advances this clock for world updates.
class demo_clock {
  uint64_t start{}, units{};

public:
  auto wait_ms(uint64_t now, int16_t delta)->uint32_t {
    if(delta <= 0) {
      return 0;
    }
    if(!units) {
      start = now;
    }
    units += delta;
    auto const due = start + (units * 125 + 128) / 256;
    if(now < due) {
      return static_cast<uint32_t>(due - now);
    }
    if(now - due > 200) {
      start += now - due; // No burst of catch-up frames after a stall.
    }
    return 0;
  }
};
} // namespace earthsiege2

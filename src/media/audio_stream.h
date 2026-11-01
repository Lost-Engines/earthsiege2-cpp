#pragma once
#include <cstdint>
#include <span>
namespace earthsiege2 {
class audio_stream {
public:
  virtual ~audio_stream() = default;
  virtual void read(std::span<int16_t> output) = 0;
};
} // namespace earthsiege2

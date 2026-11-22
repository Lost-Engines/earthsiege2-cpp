#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <vector>
#include "media/audio_stream.h"
namespace earthsiege2 {
using audio_clip = std::shared_ptr<std::vector<int16_t> const>;
class sample_output {
public:
  virtual ~sample_output() = default;
  virtual auto start(audio_clip clip, int loops = 1, int gain = 100, int pan = 32768, uint32_t pitch = 65536)
->uint64_t = 0;
  virtual void volume(uint64_t id, int gain) = 0;
  virtual void pan(uint64_t id, int value) = 0;
  virtual void pitch(uint64_t id, uint32_t value) = 0;
  virtual void stop(uint64_t id) = 0;
  virtual auto playing(uint64_t id)->bool = 0;
};
// Host PCM sink. Catalog decisions are separate from device resampling.
class audio_mixer : public sample_output {
  struct voice {
    audio_clip clip;
    uint64_t position{0};
    uint64_t id{0};
    uint32_t pitch{65536};
    int gain{100};
    int pan{32768};
    int loops{1};
  };
  std::array<voice, 128> voices;
  uint64_t serial{0};
  std::deque<int16_t> movie;
  std::shared_ptr<audio_stream> music;

public:
  auto start(audio_clip clip, int loops = 1, int gain = 100, int pan = 32768, uint32_t pitch = 65536)
->uint64_t;
  void volume(uint64_t id, int gain);
  void pan(uint64_t id, int position);
  void pitch(uint64_t id, uint32_t step);
  void stop(uint64_t id);
  auto playing(uint64_t id)->bool override;
  void append_movie(std::span<int16_t const> samples);
  void clear_movie();
  void set_music(std::shared_ptr<audio_stream> stream) {
    music = std::move(stream);
  }
  void mix(std::span<int16_t> output);
};
} // namespace earthsiege2

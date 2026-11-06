#pragma once
#include "media/audio_mixer.h"
#include "resources/binary_reader.h"
#include <array>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>
namespace earthsiege2 {
auto load_wave(bytes source) -> audio_clip;
auto load_game_sample(bytes source) -> audio_clip;
class audio_output : public sample_output {
private:
  struct device_state;
  std::unique_ptr<device_state> device;
  std::mutex mutex;
  audio_mixer mixer;
  void mix(std::span<int16_t> output);

public:
  explicit audio_output(bool enabled = true);
  ~audio_output();
  auto enabled() const -> bool {
    return device != nullptr;
  }
  auto play(audio_clip clip, bool loop = false, int gain = 100) -> uint64_t;
  auto start(audio_clip clip, int loops = 1, int gain = 100, int pan = 32768, uint32_t pitch = 65536)
      -> uint64_t;
  void volume(uint64_t id, int gain);
  void pan(uint64_t id, int value);
  void pitch(uint64_t id, uint32_t value);
  void stop(uint64_t id);
  auto playing(uint64_t id) -> bool;
  void append_movie(std::span<int16_t const> samples);
  void clear_movie();
  void music(std::shared_ptr<audio_stream> stream);
};
} // namespace earthsiege2

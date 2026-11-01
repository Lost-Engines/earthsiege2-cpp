#pragma once
#include "resources/binary_reader.h"
#include <SDL.h>
#include <array>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>
namespace earthsiege2 {
using audio_clip = std::shared_ptr<std::vector<int16_t> const>;
auto load_wave(bytes source) -> audio_clip;
auto load_game_sample(bytes source) -> audio_clip;
class audio_output {
  SDL_AudioDeviceID device{};
  std::mutex mutex;
  struct voice {
    audio_clip clip;
    size_t position{};
    int gain{};
    bool loop{};
    uint64_t id{};
  };
  std::array<voice, 32> voices;
  uint64_t serial{};
  std::deque<int16_t> movie;
  void mix(std::span<int16_t> output);

public:
  explicit audio_output(bool enabled = true);
  ~audio_output();
  auto enabled() const -> bool { return device != 0; }
  auto play(audio_clip clip, bool loop = false, int gain = 100) -> uint64_t;
  void volume(uint64_t id, int gain);
  void stop(uint64_t id);
  auto playing(uint64_t id) -> bool;
  void append_movie(std::span<int16_t const> samples);
  void clear_movie();
};
} // namespace earthsiege2

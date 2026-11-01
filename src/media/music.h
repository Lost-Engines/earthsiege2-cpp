#pragma once
#include "media/audio_stream.h"
#include <filesystem>
#include <memory>
#include <vector>
namespace earthsiege2 {
// Lossless source frames are retained at CD rate; other formats are converted
// to the same 44100 Hz stereo sink used by movies and effects.
class audio_decoder {
  struct state;
  std::unique_ptr<state> data;

public:
  explicit audio_decoder(std::filesystem::path const &path);
  ~audio_decoder();
  auto next() -> std::vector<int16_t>;
};
// Decode away from the audio callback. Buffer about one second, loop at EOF,
// and retain the playback position across preference/focus changes.
class music_stream : public audio_stream {
  struct state;
  std::unique_ptr<state> data;

public:
  explicit music_stream(std::filesystem::path const &path);
  ~music_stream();
  void enabled(bool value);
  void paused(bool value);
  void read(std::span<int16_t> output) override;
  auto error() const -> std::string;
  auto buffered() const -> size_t;
};
constexpr auto mission_music_track(int training, int launches) -> int {
  return training ? 0 : launches % 5 + 2;
}
} // namespace earthsiege2

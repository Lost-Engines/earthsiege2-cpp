#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>
namespace earthsiege2 {
// Stream the original AVI. Only the current decoded frame and pending PCM are retained.
class movie_decoder {
  struct state;
  std::unique_ptr<state> data;

public:
  explicit movie_decoder(std::filesystem::path const &path);
  ~movie_decoder();
  auto next()->bool;
  auto width() const->int;
  auto height() const->int;
  auto time() const->double;
  auto duration() const->double;
  auto pixels() const->std::span<uint32_t const>;
  auto take_audio()->std::vector<int16_t>;                                     // 44100 Hz, stereo
};
} // namespace earthsiege2

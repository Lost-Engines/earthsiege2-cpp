#include "audio_output.h"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <miniaudio.h>
#include "host.h"
namespace earthsiege2 {
auto load_wave(bytes source)->audio_clip {
  if(source.size() < 12 || std::memcmp(source.data(), "RIFF", 4) || std::memcmp(source.data() + 8, "WAVE", 4)) {
    throw std::runtime_error{"invalid WAV resource header"};
  }
  auto config{ma_decoder_config_init(ma_format_s16, 2, 44100)};
  ma_uint64 frames{};
  void *raw{nullptr};
  auto const status{ma_decode_memory(source.data(), source.size(), &config, &frames, &raw)};
  auto release{[](void *data){ma_free(data, nullptr);}};
  std::unique_ptr<void, decltype(release)> buffer{raw, release};
  if(status != MA_SUCCESS) throw std::runtime_error{std::string{"cannot decode WAV: "} + ma_result_description(status)};
  if(frames > std::numeric_limits<size_t>::max() / (2 * sizeof(int16_t))) throw std::runtime_error{"WAV resource too large"};
  auto const count{static_cast<size_t>(frames) * 2};
  auto result{std::make_shared<std::vector<int16_t>>(count)};
  if(count) std::memcpy(result->data(), raw, count * sizeof(int16_t));
  return result;
}
auto load_game_sample(bytes source)->audio_clip {
  if(source.size() >= 4 && std::memcmp(source.data(), "RIFF", 4) == 0) return load_wave(source);
  // Headerless catalogue effects are unsigned 8-bit mono at 11025 Hz.
  auto result{std::make_shared<std::vector<int16_t>>()};
  result->reserve(source.size() * 8);
  for(auto value : source) result->insert(result->end(), 8, static_cast<int16_t>((static_cast<int>(value) - 128) * 256));
  return result;
}
struct audio_output::device_state {
  ma_device value{};
  bool opened{false};
  ~device_state() {
    if(opened) ma_device_uninit(&value);
  }
};
audio_output::audio_output(bool enabled) {
  if(!enabled || headless_mode()) return;
  auto state{std::make_unique<device_state>()};
  auto config{ma_device_config_init(ma_device_type_playback)};
  config.playback.format = ma_format_s16;
  config.playback.channels = 2;
  config.sampleRate = 44100;
  config.periodSizeInFrames = 512;
  config.pUserData = this;
  config.dataCallback = [](ma_device *device, void *output, void const *, ma_uint32 frames){
    static_cast<audio_output *>(device->pUserData)->mix({static_cast<int16_t *>(output), static_cast<size_t>(frames) * 2});
  };
  auto const result{ma_device_init(nullptr, &config, &state->value)};
  if(result != MA_SUCCESS) {
    std::cerr << "Audio: " << ma_result_description(result) << '\n';
    return;
  }
  state->opened = true;
  auto const started{ma_device_start(&state->value)};
  if(started != MA_SUCCESS) {
    std::cerr << "Audio: " << ma_result_description(started) << '\n';
    return;
  }
  device = std::move(state);
}
audio_output::~audio_output() {
  device.reset();
}
auto audio_output::play(audio_clip clip, bool loop, int gain)->uint64_t {
  return start(std::move(clip), loop ? 0 : 1, gain);
}
auto audio_output::start(audio_clip clip, int loops, int gain, int pan, uint32_t pitch)->uint64_t {
  if(!device) {
    return 0;
  }
  std::scoped_lock lock{mutex};
  return mixer.start(std::move(clip), loops, gain, pan, pitch);
}
void audio_output::volume(uint64_t id, int gain) {
  std::scoped_lock lock{mutex};
  mixer.volume(id, gain);
}
void audio_output::pan(uint64_t id, int value) {
  std::scoped_lock lock{mutex};
  mixer.pan(id, value);
}
void audio_output::pitch(uint64_t id, uint32_t value) {
  std::scoped_lock lock{mutex};
  mixer.pitch(id, value);
}
void audio_output::stop(uint64_t id) {
  std::scoped_lock lock{mutex};
  mixer.stop(id);
}
auto audio_output::playing(uint64_t id)->bool {
  std::scoped_lock lock{mutex};
  return mixer.playing(id);
}
void audio_output::append_movie(std::span<int16_t const> samples) {
  if(device) {
    std::scoped_lock lock{mutex};
    mixer.append_movie(samples);
  }
}
void audio_output::clear_movie() {
  std::scoped_lock lock{mutex};
  mixer.clear_movie();
}
void audio_output::music(std::shared_ptr<audio_stream> stream) {
  std::scoped_lock lock{mutex};
  mixer.set_music(std::move(stream));
}
void audio_output::mix(std::span<int16_t> output) {
  std::scoped_lock lock{mutex};
  mixer.mix(output);
}
} // namespace earthsiege2

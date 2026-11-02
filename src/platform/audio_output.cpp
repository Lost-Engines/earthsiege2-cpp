#include "audio_output.h"
#include <algorithm>
#include <cstring>
#include <climits>
#include <iostream>
#include <stdexcept>
namespace earthsiege2 {
auto load_wave(bytes source) -> audio_clip {
  if(source.size() > INT_MAX)
    throw std::runtime_error{"WAV resource too large"};
  SDL_AudioSpec input{};
  uint8_t *raw{};
  uint32_t length{};
  if(!SDL_LoadWAV_RW(SDL_RWFromConstMem(source.data(), int(source.size())), 1, &input, &raw, &length))
    throw std::runtime_error{SDL_GetError()};
  std::unique_ptr<uint8_t, decltype(&SDL_FreeWAV)> buffer{raw, SDL_FreeWAV};
  SDL_AudioCVT convert{};
  if(SDL_BuildAudioCVT(&convert, input.format, input.channels, input.freq, AUDIO_S16SYS, 2, 44100) < 0)
    throw std::runtime_error{SDL_GetError()};
  if(length > INT_MAX)
    throw std::runtime_error{"WAV payload too large"};
  std::vector<uint8_t> converted(size_t(length) * convert.len_mult);
  std::memcpy(converted.data(), raw, length);
  convert.buf = converted.data();
  convert.len = int(length);
  if(SDL_ConvertAudio(&convert) < 0)
    throw std::runtime_error{SDL_GetError()};
  auto result = std::make_shared<std::vector<int16_t>>(size_t(convert.len_cvt) / 2);
  std::memcpy(result->data(), converted.data(), result->size() * 2);
  return result;
}
auto load_game_sample(bytes source) -> audio_clip {
  if(source.size() >= 4 && std::memcmp(source.data(), "RIFF", 4) == 0)
    return load_wave(source);
  // Headerless catalog effects are unsigned 8-bit mono at 11025 Hz.
  auto result = std::make_shared<std::vector<int16_t>>();
  result->reserve(source.size() * 8);
  for(auto value : source)
    result->insert(result->end(), 8, int16_t((int(value) - 128) * 256));
  return result;
}
audio_output::audio_output(bool enabled) {
  if(!enabled)
    return;
  if(SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
    std::cerr << "Audio: " << SDL_GetError() << '\n';
    return;
  }
  SDL_AudioSpec desired{};
  desired.freq = 44100;
  desired.format = AUDIO_S16SYS;
  desired.channels = 2;
  desired.samples = 512;
  desired.userdata = this;
  desired.callback = [](void *self, uint8_t *bytes, int count) {
    static_cast<audio_output *>(self)->mix({reinterpret_cast<int16_t *>(bytes), size_t(count) / 2});
  };
  device = SDL_OpenAudioDevice(nullptr, 0, &desired, nullptr, 0);
  if(!device)
    std::cerr << "Audio: " << SDL_GetError() << '\n';
  else
    SDL_PauseAudioDevice(device, 0);
}
audio_output::~audio_output() {
  if(device)
    SDL_CloseAudioDevice(device);
}
auto audio_output::play(audio_clip clip, bool loop, int gain) -> uint64_t {
  return start(std::move(clip), loop ? 0 : 1, gain);
}
auto audio_output::start(audio_clip clip, int loops, int gain, int pan, uint32_t pitch) -> uint64_t {
  if(!device)
    return 0;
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
auto audio_output::playing(uint64_t id) -> bool {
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

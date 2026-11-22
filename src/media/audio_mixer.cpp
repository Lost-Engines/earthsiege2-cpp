#include "audio_mixer.h"
#include <algorithm>
namespace earthsiege2 {
auto audio_mixer::start(audio_clip clip, int loops, int gain, int pan, uint32_t pitch)->uint64_t {
  if(!clip || clip->size() < 2 || clip->size() % 2) {
    return 0;
  }
  auto at = std::ranges::find_if(voices, [](auto const &v){return !v.clip;});
  if(at == voices.end()) {
    return 0;
  }
  *at = {std::move(clip), 0, ++serial, pitch, std::clamp(gain, 0, 100), std::clamp(pan, 0, 65535),
         std::max(loops, 0)};
  return serial;
}
void audio_mixer::volume(uint64_t id, int gain) {
  for(auto &v : voices) {
    if(v.id == id) {
      v.gain = std::clamp(gain, 0, 100);
    }
  }
}
void audio_mixer::pan(uint64_t id, int position) {
  for(auto &v : voices) {
    if(v.id == id) {
      v.pan = std::clamp(position, 0, 65535);
    }
  }
}
void audio_mixer::pitch(uint64_t id, uint32_t step) {
  for(auto &v : voices) {
    if(v.id == id) {
      v.pitch = step;
    }
  }
}
void audio_mixer::stop(uint64_t id) {
  for(auto &v : voices) {
    if(v.id == id) {
      v = {};
    }
  }
}
auto audio_mixer::playing(uint64_t id)->bool {
  return id && std::ranges::any_of(voices, [&](auto const &v){return v.id == id && bool(v.clip);});
}
void audio_mixer::append_movie(std::span<int16_t const> samples) {
  movie.insert(movie.end(), samples.begin(), samples.end());
}
void audio_mixer::clear_movie() {
  movie.clear();
}
void audio_mixer::mix(std::span<int16_t> output) {
  if(music) {
    music->read(output);
  } else {
    std::fill(output.begin(), output.end(), 0);
  }
  for(size_t frame{0}; frame + 1 < output.size(); frame += 2) {
    std::array<int64_t, 2> value{output[frame], output[frame + 1]};
    for(int ch{0}; ch < 2; ++ch) {
      if(!movie.empty()) {
        value[ch] += movie.front();
        movie.pop_front();
      }
    }
    for(auto &v : voices) {
      if(v.clip) {
        auto source = size_t(v.position >> 16) * 2;
        int left = v.pan <= 32768 ? 32768 : 65535 - v.pan;
        int right = v.pan >= 32768 ? 32768 : v.pan;
        value[0] += int64_t(v.clip->at(source)) * v.gain * left / (100 * 32768);
        value[1] += int64_t(v.clip->at(source + 1)) * v.gain * right / (100 * 32768);
        v.position += v.pitch;
        uint64_t length = (v.clip->size() / 2) << 16;
        if(v.position >= length) {
          uint64_t crossed = v.position / length;
          if(v.loops && crossed >= uint64_t(v.loops)) {
            v = {};
          } else {
            v.position %= length;
            if(v.loops) {
              v.loops -= int(crossed);
            }
          }
        }
      }
    }
    for(int ch{0}; ch < 2; ++ch) {
      output[frame + ch] = int16_t(std::clamp<int64_t>(value[ch], -32768, 32767));
    }
  }
}
} // namespace earthsiege2

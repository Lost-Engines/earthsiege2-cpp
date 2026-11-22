#pragma once
#include <functional>
#include <map>
#include "media/audio_mixer.h"
#include "simulation/mission_combat.h"
#include "simulation/sound_catalog.h"
namespace earthsiege2 {
// Catalog resource handles retain only the most recent playback handle, just
// like SFX. Older overlapping copies run independently until their sample ends.
class mission_audio {
  struct voice {
    uint64_t handle{0};
    int gain{0};
    int pan{32768};
    uint32_t pitch{65536};
    bool resume{false};
  };
  struct speech_slot {
    std::string name;
    uint32_t last_use{0};
    uint64_t handle{0};
  };
  sample_output *output;
  random_state &random;
  sound_catalog catalog;
  std::function<audio_clip(std::string const &)> load;
  std::vector<voice> voices;
  std::array<speech_slot, 5> speech;
  std::vector<uint64_t> owned;
  std::map<std::string, audio_clip> cache;
  model_transform listener{rotation_transform({})};
  auto sample(std::string const &name)->audio_clip;
  void apply(std::span<sound_request const> requests);
  void start(int id);

public:
  mission_audio(std::span<attributed_string const> strings, random_state &rng, sample_output *backend,
                std::function<audio_clip(std::string const &)> loader);
  ~mission_audio();
  mission_audio(mission_audio const &) = delete;
  auto operator=(mission_audio const &)->mission_audio & = delete;
  void settings(bool music, bool effects);
  void camera(model_transform const &eye) {
    listener = inverse_transform(eye);
  }
  auto listener_transform() const->model_transform const & {
    return listener;
  }
  void play(int id, std::optional<vec3<int32_t>> point = {});
  void position(int id, vec3<int32_t> const &point);
  void pitch(int id, uint32_t value);
  void stop(int id);
  auto playing(int id)->bool;
  auto speak(std::string const &name, uint32_t tick)->int;
  void handle(combat_event const &event);
  void suspend();
  void resume();
};
} // namespace earthsiege2

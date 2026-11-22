#include "mission_audio.h"
#include <algorithm>
namespace earthsiege2 {
mission_audio::mission_audio(std::span<attributed_string const> strings, random_state &rng,
                             sample_output *backend, std::function<audio_clip(std::string const &)> loader)
    : output{backend},
      random{rng},
      catalog{strings},
      load{std::move(loader)},
      voices(catalog.size()) {
  for(size_t i{0}; i < voices.size(); ++i) {
    voices[i].gain = catalog.volume(int(i));
  }
}
mission_audio::~mission_audio() {
  if(output) {
    for(auto id : owned) {
      output->stop(id);
    }
  }
}
auto mission_audio::sample(std::string const &name)->audio_clip {
  auto at = cache.find(name);
  if(at == cache.end()) {
    at = cache.emplace(name, load(name)).first;
  }
  return at->second;
}
void mission_audio::start(int id) {
  if(!output) {
    return;
  }
  auto &v{voices.at(id)};
  auto const &row{catalog.at(id)};
  v.handle = output->start(sample("hmi/" + normalise_path(row.name)), row.loops, v.gain, v.pan, v.pitch);
  std::erase_if(owned, [&](auto h){return !output->playing(h);});
  if(v.handle) {
    owned.push_back(v.handle);
  }
}
void mission_audio::apply(std::span<sound_request const> requests) {
  for(auto const &r : requests) {
    auto &v{voices.at(r.id)};
    if(r.operation == sound_operation::volume) {
      v.gain = r.value;
      if(output) {
        output->volume(v.handle, v.gain);
      }
    } else if(r.operation == sound_operation::pan) {
      v.pan = r.value;
      if(output) {
        output->pan(v.handle, v.pan);
      }
    } else {
      start(r.id);
    }
  }
}
void mission_audio::settings(bool music, bool effects) {
  auto old_music = catalog.music;
  auto old_effects = catalog.effects;
  catalog.music = music;
  catalog.effects = effects;
  for(size_t i{0}; i < voices.size(); ++i) {
    if(i < 10 ? music != old_music : effects != old_effects) {
      auto &v{voices[i]};
      v.gain = catalog.volume(int(i));
      if(output) {
        output->volume(v.handle, v.gain);
      }
    }
  }
}
void mission_audio::play(int id, std::optional<vec3<int32_t>> point) {
  if(!output || id < 0 || size_t(id) >= voices.size()) {
    return;
  }
  if(point) {
    point = transform_point(*point, listener);
  }
  apply(catalog.play(id, point, random));
}
void mission_audio::position(int id, vec3<int32_t> const &point) {
  if(!output || id < 0 || size_t(id) >= voices.size()) {
    return;
  }
  std::vector<sound_request> changes;
  catalog.place(id, transform_point(point, listener), changes);
  apply(changes);
}
void mission_audio::pitch(int id, uint32_t value) {
  auto &v{voices.at(id)};
  v.pitch = value;
  if(output) {
    output->pitch(v.handle, value);
  }
}
void mission_audio::stop(int id) {
  if(output) {
    output->stop(voices.at(id).handle);
  }
}
auto mission_audio::playing(int id)->bool {
  return output && output->playing(voices.at(id).handle);
}
auto mission_audio::speak(std::string const &name, uint32_t tick)->int {
  if(!output) {
    return -1;
  }
  auto at = std::ranges::find(speech, name, &speech_slot::name);
  if(at == speech.end()) {
    at = std::ranges::min_element(speech, {}, &speech_slot::last_use);
    output->stop(at->handle);
    at->name = name;
  }
  at->last_use = tick;
  at->handle = output->start(sample(name));
  std::erase_if(owned, [&](auto h){return !output->playing(h);});
  if(at->handle) {
    owned.push_back(at->handle);
  }
  return int(at - speech.begin());
}
void mission_audio::handle(combat_event const &e) {
  switch(e.kind) {
  case combat_event_kind::sound:
    play(e.value, e.position);
    break;
  case combat_event_kind::sound_local:
    play(e.value);
    break;
  case combat_event_kind::sound_stop:
    stop(e.value);
    break;
  case combat_event_kind::sound_pitch:
    pitch(e.value, uint32_t(e.other));
    break;
  case combat_event_kind::sound_position:
    position(e.value, e.position);
    break;
  case combat_event_kind::presentation_random:
    random.bounded(e.value);
    break;
  default:
    break;
  }
}
void mission_audio::suspend() {
  if(!output) {
    return;
  }
  for(size_t i{0}; i < voices.size(); ++i) {
    auto &v{voices[i]};
    v.resume = catalog.at(int(i)).loops == 0 && output->playing(v.handle);
    output->stop(v.handle);
  }
  for(auto &s : speech) {
    output->stop(s.handle);
  }
}
void mission_audio::resume() {
  for(size_t i{0}; i < voices.size(); ++i) {
    if(voices[i].resume) {
      voices[i].resume = false;
      start(int(i));
    }
  }
}
} // namespace earthsiege2

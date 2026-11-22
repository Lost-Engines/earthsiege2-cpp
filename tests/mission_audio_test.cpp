#include <cstdlib>
#include <format>
#include <iostream>
#include <set>
#include "media/mission_audio.h"
#include "resources/resource_store.h"
using earthsiege2::audio_clip;
using earthsiege2::audio_mixer;
using earthsiege2::binary_reader;
using earthsiege2::combat_event_kind;
using earthsiege2::mission_audio;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::read_string_groups;
using earthsiege2::resource_store;
using earthsiege2::rotation_transform;
using earthsiege2::sample_output;
using earthsiege2::vec3;
void require(bool ok, char const *message) {
  if(!ok) {
    throw std::runtime_error{message};
  }
}
struct output : sample_output {
  audio_mixer pcm;
  uint64_t last{0};
  int starts{0};
  int loops{0};
  int gain{0};
  int pan_value{0};
  uint32_t pitch_value{0};
  std::vector<uint64_t> stopped;
  auto start(audio_clip clip, int n = 1, int g = 100, int p = 32768, uint32_t rate = 65536)
->uint64_t override {
    ++starts;
    loops = n;
    gain = g;
    pan_value = p;
    pitch_value = rate;
    return last = pcm.start(clip, n, g, p, rate);
  }
  void volume(uint64_t id, int n) override {
    pcm.volume(id, n);
  }
  void pan(uint64_t id, int n) override {
    pcm.pan(id, n);
  }
  void pitch(uint64_t id, uint32_t n) override {
    pcm.pitch(id, n);
  }
  void stop(uint64_t id) override {
    if(id) {
      stopped.push_back(id);
    }
    pcm.stop(id);
  }
  auto playing(uint64_t id)->bool override {
    return pcm.playing(id);
  }
};
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"game and native speech fixture required"};
  }
  resource_store r{argv[1]};
  auto rows = read_string_groups(r.read("str/sounds.str")).at(0);
  output sink;
  random_state rng;
  std::vector<std::string> loaded;
  auto clip = std::make_shared<std::vector<int16_t>>(2, 10000);
  auto load{[&](std::string const &name)->audio_clip {
    loaded.push_back(name);
    return clip;
  }};
  {
    mission_audio audio{rows, rng, &sink, load};
    audio.play(23);
    require(sink.loops == 5 && loaded.back() == "hmi/warn1.wav", "normal bank/repeat count");
    std::array<int16_t, 12> pixels{};
    sink.pcm.mix(pixels);
    require(pixels[0] == 2900 && pixels[8] == 2900 && pixels[10] == 0,
            "finite warning repeats through catalog");
    audio.play(51);
    auto first = sink.last;
    audio.play(51);
    auto second = sink.last;
    require(sink.playing(first) && sink.playing(second), "catalog copies must overlap");
    audio.position(51, {0, 0, 0});
    audio.stop(51);
    require(sink.playing(first) && !sink.playing(second), "stop only the current catalog playback");
    sink.pcm.mix(pixels);
    require(pixels[0] == 3900 && pixels[1] == 3900, "older copy retains original pan");
    audio.play(45);
    audio.pitch(45, 42000);
    audio.suspend();
    require(!audio.playing(45), "suspend looping resource");
    audio.resume();
    require(audio.playing(45) && sink.pitch_value == 42000 && sink.loops == 0,
            "resume loop at retained pitch");
    audio.settings(true, false);
    audio.play(19);
    require(sink.gain == 0, "local muted play still starts");
    int before = sink.starts;
    audio.play(29, vec3<int32_t>{0, 0, 0});
    require(sink.starts == before, "muted positional play is silent");
    audio.settings(true, true);
    auto frame = rotation_transform({0, 0, 0});
    frame.translation = {100000, 200000, 300000};
    audio.camera(frame);
    audio.play(29, frame.translation);
    require(sink.starts == before + 1 && sink.pan_value == 0 && sink.gain == 97,
            "sound at translated listener has native hard-left pan");
    auto check = rng;
    check.bounded(50);
    audio.handle({combat_event_kind::presentation_random, -1, -1, 50});
    require(rng.snapshot().words == check.snapshot().words && rng.snapshot().first == check.snapshot().first,
            "explosion presentation RNG draw");
  }
  require(!sink.playing(sink.last), "mission destruction releases voices");
  auto raw = read_file(argv[2]);
  binary_reader f{raw};
  auto signature = f.take(8);
  require(std::string(signature.begin(), signature.end()) == "ES2VOI01", "speech fixture signature");
  auto integer{[&]{return f.integer<uint32_t>();}};
  auto histories = integer();
  auto steps = integer();
  for(unsigned h{0}; h < histories; ++h) {
    output backend;
    random_state random;
    mission_audio audio{rows, random, &backend, load};
    std::map<unsigned, uint64_t> latest;
    for(unsigned j{0}; j < steps; ++j) {
      auto name = integer();
      auto tick = integer();
      auto slot = integer();
      auto count = integer();
      backend.stopped.clear();
      int starts = backend.starts;
      require(audio.speak(std::format("simvoice/cvm_{:04}.wav", name), tick) == int(slot),
              "native speech LRU slot");
      std::vector<uint64_t> stops;
      unsigned plays{0};
      for(unsigned k{0}; k < count; ++k) {
        auto op = integer();
        auto id = integer();
        if(op == 1) {
          stops.push_back(latest.at(id));
        }
        if(op == 2) {
          ++plays;
          latest[id] = backend.last;
        }
      }
      require(backend.stopped == stops, "native speech eviction interrupts most recent copy");
      require(backend.starts - starts == int(plays), "native speech playback count");
      // Model real time between requests so the host's finite voice pool is not
      // exhausted by this deliberately accelerated test.
      std::array<int16_t, 2> output;
      backend.pcm.mix(output);
    }
  }
  f.require_end();
  std::cout << histories * steps
            << " native speech requests; mission mixing, focus, categories and positioning pass\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

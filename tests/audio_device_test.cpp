#include <chrono>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <thread>
#include "platform/audio_output.h"
namespace es = earthsiege2;
namespace {
void require(bool condition, char const *message) {
  if(!condition) throw std::runtime_error{message};
}
}
int main() try {
  auto clip{std::make_shared<std::vector<int16_t>>(4410 * 2, 0)};
  for(int round{0}; round < 2; ++round) {
    es::audio_output audio;
    require(audio.enabled(), "audio test requires an available output device");
    auto id{audio.start(clip)};
    require(id != 0, "voice did not start");
    auto const deadline{std::chrono::steady_clock::now() + std::chrono::seconds{3}};
    while(audio.playing(id) && std::chrono::steady_clock::now() < deadline) {
      std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
    require(!audio.playing(id), "device callback did not consume the voice");
    id = audio.start(clip, 0);
    audio.volume(id, 25);
    audio.pan(id, 0);
    audio.pitch(id, 32768);
    require(audio.playing(id), "looping voice stopped");
    audio.stop(id);
    require(!audio.playing(id), "voice stop failed");
    audio.append_movie(*clip);
    audio.clear_movie();
    // Shutdown must join the device callback before releasing the mixer.
    audio.start(clip, 0);
  }
  std::cout << "miniaudio device opening, callbacks, voices and repeated shutdown pass\n";
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}

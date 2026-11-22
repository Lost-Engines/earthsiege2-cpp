#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <thread>
#include "media/music.h"
#include "resources/binary_reader.h"
#include "resources/binary_writer.h"
using earthsiege2::audio_decoder;
using earthsiege2::binary_writer;
using earthsiege2::crc32;
using earthsiege2::mission_music_track;
using earthsiege2::music_stream;
void require(bool ok, char const *message) {
  if(!ok) {
    throw std::runtime_error{message};
  }
}
int main(int argc, char **argv) try {
  if(argc != 4) {
    throw std::runtime_error{"music directory, manifest and temp directory required"};
  }
  std::ifstream manifest{argv[2]};
  std::string name;
  size_t length;
  size_t total{0};
  uint32_t checksum;
  unsigned tracks{0};
  while(manifest >> name >> length >> checksum) {
    audio_decoder decoder{std::filesystem::path{argv[1]} / name};
    binary_writer pcm;
    for(;;) {
      auto block = decoder.next();
      if(block.empty()) {
        break;
      }
      for(auto sample : block) {
        pcm.integer(sample);
      }
    }
    auto bytes = pcm.take();
    require(bytes.size() == length && crc32(bytes) == checksum,
            "streamed CD PCM differs from original BIN sectors");
    total += length;
    ++tracks;
  }
  require(tracks == 6, "six CD tracks required");
  for(int training : {0, 1, 4}) {
    for(int launch{0}; launch < 30; ++launch) {
      require(mission_music_track(training, launch) == (training ? 0 : std::array{2, 3, 4, 5, 6}[launch % 5]),
              "mission track rotation/training silence");
    }
  }
  std::filesystem::create_directories(argv[3]);
  auto path = std::filesystem::path{argv[3]} / "stream-loop.wav";
  binary_writer wav;
  auto tag{[&](char const *text){
    for(int i{0}; i < 4; ++i) {
      wav.integer(uint8_t(text[i]));
    }
  }};
  tag("RIFF");
  wav.integer(uint32_t(36 + 64 * 4));
  tag("WAVE");
  tag("fmt ");
  wav.integer(uint32_t(16));
  wav.integer(uint16_t(1));
  wav.integer(uint16_t(2));
  wav.integer(uint32_t(44100));
  wav.integer(uint32_t(176400));
  wav.integer(uint16_t(4));
  wav.integer(uint16_t(16));
  tag("data");
  wav.integer(uint32_t(64 * 4));
  for(int i{0}; i < 64; ++i) {
    wav.integer(int16_t(1000 + i));
    wav.integer(int16_t(-1000 - i));
  }
  auto bytes = wav.take();
  {
    std::ofstream file{path, std::ios::binary};
    file.write(reinterpret_cast<char const *>(bytes.data()), bytes.size());
  }
  {
    music_stream stream{path};
    size_t cursor{0};
    auto check{[&]{
      auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{5};
      while(stream.buffered() < 32 && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
      }
      require(stream.error().empty() && stream.buffered() >= 32, "background stream refill");
      std::array<int16_t, 32> block;
      stream.read(block);
      for(size_t i{0}; i < block.size(); i += 2) {
        int sample = 1000 + int(cursor++ % 64);
        require(block[i] == sample && block[i + 1] == -sample, "stream loop sample continuity");
      }
    }};
    check();
    stream.enabled(false);
    std::array<int16_t, 32> silence;
    stream.read(silence);
    require(std::ranges::all_of(silence, [](int s){return s == 0;}), "music preference mutes");
    stream.enabled(true);
    check();
    stream.paused(true);
    stream.read(silence);
    require(std::ranges::all_of(silence, [](int s){return s == 0;}), "focus loss pauses music");
    stream.paused(false);
    for(int i{0}; i < 10; ++i) {
      check();
    }
    stream.paused(true);                                                       // Destruction must wake the waiting decode thread.
  }
  std::cout << tracks << " CD tracks / " << total
            << " PCM bytes match disc sectors; looping, mute and focus resume pass\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

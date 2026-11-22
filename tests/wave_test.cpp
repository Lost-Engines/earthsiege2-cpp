#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "platform/audio_output.h"
namespace es = earthsiege2;
namespace {
void require(bool condition, char const *message) {
  if(!condition) throw std::runtime_error{message};
}
auto wave(uint16_t channels, uint16_t bits, uint32_t rate, std::vector<uint8_t> const &samples)->std::vector<uint8_t> {
  std::vector<uint8_t> result;
  auto word{[&](uint32_t value, unsigned int bytes){
    for(unsigned int i{0}; i < bytes; ++i) result.push_back(static_cast<uint8_t>(value >> (8 * i)));
  }};
  auto tag{[&](char const *text){result.insert(result.end(), text, text + 4);}};
  tag("RIFF");
  word(static_cast<uint32_t>(samples.size()) + 36, 4);
  tag("WAVE");
  tag("fmt ");
  word(16, 4);
  word(1, 2);
  word(channels, 2);
  word(rate, 4);
  word(rate * channels * bits / 8, 4);
  word(channels * bits / 8, 2);
  word(bits, 2);
  tag("data");
  word(static_cast<uint32_t>(samples.size()), 4);
  result.insert(result.end(), samples.begin(), samples.end());
  return result;
}
} // anonymous namespace
int main() try {
  std::vector<int16_t> const expected{-32768, 32767, -1000, 1000, 0, -1, 12345, -12345};
  std::vector<uint8_t> source;
  for(auto value : expected) {
    source.push_back(static_cast<uint8_t>(value));
    source.push_back(static_cast<uint8_t>(static_cast<uint16_t>(value) >> 8));
  }
  require(*es::load_wave(wave(2, 16, 44100, source)) == expected, "16-bit stereo PCM changed");
  auto mono{es::load_wave(wave(1, 8, 44100, {0, 128, 255}))};
  require(*mono == std::vector<int16_t>{-32768, -32768, 0, 0, 32512, 32512}, "unsigned mono conversion levels");
  for(uint32_t rate : {11025, 22050}) {
    auto silence{es::load_wave(wave(1, 8, rate, std::vector<uint8_t>(rate, 128)))};
    require(silence->size() == 88200, "resampling changed clip duration");
    for(auto value : *silence) require(value == 0, "resampling introduced DC into silence");
  }
  bool rejected{false};
  try {
    es::load_wave(std::array<uint8_t, 4>{'R', 'I', 'F', 'F'});
  } catch(std::runtime_error const &) {
    rejected = true;
  }
  require(rejected, "truncated resource header accepted");
  es::audio_output disabled{false};
  require(!disabled.enabled() && disabled.start(mono) == 0, "disabled audio opens a device or starts a voice");
  std::cout << "miniaudio PCM levels, stereo ordering, resampled duration and disabled output pass\n";
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "media/audio_mixer.h"
using earthsiege2::audio_mixer;
void require(bool b, char const *s) {
  if(!b) {
    throw std::runtime_error{s};
  }
}
int main() try {
  auto clip =
      std::make_shared<std::vector<int16_t>>(std::initializer_list<int16_t>{1000, -1000, 2000, -2000});
  audio_mixer m;
  std::array<int16_t, 24> out{};
  auto id = m.start(clip, 5);
  m.mix(out);
  for(int i = 0; i < 10; ++i) {
    require(out[i * 2] == (i % 2 ? 2000 : 1000) && out[i * 2 + 1] == -out[i * 2], "finite repeats");
  }
  require(!m.playing(id) && out[20] == 0 && out[22] == 0, "finite loop end");
  id = m.start(clip, 0, 100, 0, 32768);
  std::array<int16_t, 8> small;
  m.mix(small);
  require(small == std::array<int16_t, 8>{1000, 0, 1000, 0, 2000, 0, 2000, 0}, "left pan/half pitch");
  m.pan(id, 65535);
  m.pitch(id, 131072);
  m.volume(id, 50);
  m.mix(small);
  require(small == std::array<int16_t, 8>{0, -500, 0, -500, 0, -500, 0, -500},
          "right pan/double pitch/live gain");
  auto other = m.start(clip, 1);
  m.stop(id);
  m.mix(small);
  require(small == std::array<int16_t, 8>{1000, -1000, 2000, -2000, 0, 0, 0, 0} && !m.playing(other),
          "independent overlapping handles");
  m.append_movie(*clip);
  m.start(clip, 1);
  m.mix(small);
  require(small == std::array<int16_t, 8>{2000, -2000, 4000, -4000, 0, 0, 0, 0}, "movie/voice coexistence");
  auto loud = std::make_shared<std::vector<int16_t>>(2, 30000);
  m.start(loud);
  m.start(loud);
  m.mix(small);
  require(small[0] == 32767 && small[1] == 32767, "saturating sum");
  std::cout << "PCM repeats, pan, pitch, live changes, overlap and movie mixing pass\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

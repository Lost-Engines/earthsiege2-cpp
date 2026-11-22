#include "speech_timeline.h"
namespace earthsiege2 {
void speech_timeline::start(bytes const &source, uint32_t now) {
  script.clear();
  if(!source.empty()) {
    binary_reader reader{source};
    auto size = reader.integer<uint32_t>();
    if(size % 2 != 0 || size != source.size() - 4) {
      throw std::runtime_error{"invalid SNC script length"};
    }
    auto data = reader.take(size);
    script.assign(data.begin(), data.end());
    for(size_t i = 0; i < script.size(); i += 2) {
      if(script[i] >= 24 || script[i + 1] >= 128) {
        throw std::runtime_error{"invalid SNC frame or duration"};
    }
      }
  }
  script.push_back(255);
  deadline = now;
  cursor = 0;
  advance(now);
}
void speech_timeline::advance(uint32_t now) {
  do {
    frame = int8_t(script.at(cursor++));
    if(frame == -1) {
      return;
    }
    deadline += int8_t(script.at(cursor++));
  } while(now > deadline);
}
void speech_timeline::service(uint32_t now) {
  if(frame != -1 && now >= deadline) {
    advance(now);
  }
}
} // namespace earthsiege2

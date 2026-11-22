#pragma once
#include <array>
#include <cstdint>
namespace earthsiege2 {
struct radio_box {
  bool occupied{false};
  bool destroyed{false};
  bool comms_out{false};
  int message{0};
  int token{0};
  int phase{0};
  int previous{0};
  uint32_t deadline{0};
};
struct squad_radio {
  std::array<radio_box, 3> boxes;
  int speaker{-1};
  bool repaint{false};
};
class radio_hooks {
public:
  virtual ~radio_hooks() = default;
  virtual void service_speech() = 0;
  virtual auto start_speech(int slot)->bool = 0;
  virtual auto speech_frame(int slot)->int = 0;
  virtual void ready(int token) = 0;
  virtual void cancel(int token) = 0;
  virtual auto static_playing()->bool = 0;
  virtual void hiss() = 0;
  virtual void idle(int slot) = 0;
  virtual auto flush(int slot)->bool = 0;
  virtual void static_frame(int slot) = 0;
  virtual void portrait(int slot, int frame) = 0;
  virtual void scream(int slot) = 0;
};
void service_radio(squad_radio &state, uint32_t now, radio_hooks &hooks);
} // namespace earthsiege2

#pragma once
#include <cstdint>
#include <functional>
#include <list>
#include <span>
#include <string>
namespace earthsiege2 {
struct queued_message {
  int id{0};
  int subject{-1};
  int variant{0};
  int priority{0};
  int clip{0};
  std::string text;
  uint32_t min_time{0};
  uint32_t max_time{0};
  uint32_t min_wait{0};
  uint32_t max_wait{0};
  uint32_t token{0};
};
// Both original channels share these queue and timing rules. The pilot portrait
// marks its message ready; the computer ticker does so on the following frame.
class message_port {
  std::list<queued_message> queue_;
  queued_message *current_{nullptr};
  uint32_t serial_{0};
  void pop();

public:
  bool due{false};
  bool ready{false};
  bool cancelled{false};
  bool shown{false};
  bool suppressed{false};
  std::function<void(queued_message const &)> begin;
  std::function<bool(queued_message const &)> show;
  std::function<bool()> erase;
  void post(int subject, std::string text, std::span<uint8_t const> attributes, uint32_t now);
  auto withdraw(int id, int subject)->bool;
  void tick(uint32_t now, bool disabled = false);
  auto queued() const->std::list<queued_message> const & {
    return queue_;
  }
  auto current() const->queued_message const * {
    return current_;
  }
};
class computer_messages {
  auto show(queued_message const &message)->bool;
  auto erase()->bool;
  uint32_t now_{0};

public:
  message_port port;
  int mode{2};
  bool disabled{false};
  bool external{false};
  bool blink{false};
  bool erased{false};
  std::string text;
  uint32_t shown_at{0};
  uint32_t last_at{0};
  int last_id{-1};
  int scroll_x{0};
  int right{0};
  std::function<void(int)> tone;
  std::function<void(int)> speak;
  computer_messages();
  computer_messages(computer_messages const &) = delete;
  auto operator=(computer_messages const &)->computer_messages & = delete;
  void update(uint32_t now);
};
} // namespace earthsiege2

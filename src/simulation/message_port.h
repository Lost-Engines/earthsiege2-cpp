#pragma once
#include <cstdint>
#include <functional>
#include <list>
#include <span>
#include <string>
namespace earthsiege2 {
struct queued_message {
  int id{}, subject{-1}, variant{}, priority{}, clip{};
  std::string text;
  uint32_t min_time{}, max_time{}, min_wait{}, max_wait{};
  uint32_t token{};
};
// Both original channels share these queue and timing rules. The pilot portrait
// marks its message ready; the computer ticker does so on the following frame.
class message_port {
  std::list<queued_message> queue_;
  queued_message *current_{};
  uint32_t serial_{};
  void pop();

public:
  bool due{}, ready{}, cancelled{}, shown{}, suppressed{};
  std::function<void(queued_message const &)> begin;
  std::function<bool(queued_message const &)> show;
  std::function<bool()> erase;
  void post(int subject, std::string text, std::span<uint8_t const> attributes, uint32_t now);
  auto withdraw(int id, int subject) -> bool;
  void tick(uint32_t now, bool disabled = false);
  auto queued() const -> std::list<queued_message> const & {
    return queue_;
  }
  auto current() const -> queued_message const * {
    return current_;
  }
};
class computer_messages {
  auto show(queued_message const &message) -> bool;
  auto erase() -> bool;
  uint32_t now_{};

public:
  message_port port;
  int mode{2};
  bool disabled{}, external{}, blink{}, erased{};
  std::string text;
  uint32_t shown_at{}, last_at{};
  int last_id{-1}, scroll_x{}, right{};
  std::function<void(int)> tone, speak;
  computer_messages();
  computer_messages(computer_messages const &) = delete;
  auto operator=(computer_messages const &) -> computer_messages & = delete;
  void update(uint32_t now);
};
} // namespace earthsiege2

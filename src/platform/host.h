#pragma once
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <string_view>
#include <thread>
namespace earthsiege2 {
inline bool environment_enabled(char const *name) {
  auto const *value{std::getenv(name)};
  return value && std::string_view{value} == "1";
}
inline bool headless_mode() {
  return environment_enabled("EARTHSIEGE2_HEADLESS");
}
inline auto const host_epoch{std::chrono::steady_clock::now()};
inline auto ticks()->uint64_t {
  return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - host_epoch).count());
}
inline void sleep_ms(uint32_t milliseconds) {
  std::this_thread::sleep_for(std::chrono::milliseconds{milliseconds});
}
} // namespace earthsiege2

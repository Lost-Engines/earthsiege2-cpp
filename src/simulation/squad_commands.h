#pragma once
#include <functional>
#include "simulation/herc_policy.h"
namespace earthsiege2 {
struct squad_command {
  int16_t verb{0};
  size_t issuer{0};
  vec3<int32_t> point{};
  int subject{-1};
};
struct squad_command_state {
  vec3<int32_t> destination{};
  int guard_target{-1};
  int16_t required_tier{0};
  bool fire_at_will{false};
};
class squad_command_world : public herc_policy_world {
public:
  virtual auto squad_state(size_t id)->squad_command_state & = 0;
  virtual auto guarded_unit(size_t id)->int = 0;
  virtual auto player_selection() const->int = 0;
  virtual void reply(size_t id, int value) = 0;
};
auto receive_squad_command(size_t recipient, squad_command const &order, int prior_reply,
                           squad_command_world &world)->bool;
// Receiver callback allows ranking to be checked independently of the receiver.
auto broadcast_squad_command(std::span<size_t const> members, squad_command const &order,
                             squad_command_world &world, std::function<bool(size_t, int)> const &receive)
->bool;
} // namespace earthsiege2

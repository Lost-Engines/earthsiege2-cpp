#include "squad.h"
#include <stdexcept>
#include "resources/binary_writer.h"

namespace earthsiege2 {

auto read_squad(bytes data)->squad_data {
  binary_reader file{data, "squad"};
  squad_data result;
  result.player = file.integer<int16_t>();
  auto const count{file.integer<uint16_t>()};
  if(!count || count > 4 || result.player < 0 || result.player >= count || count > file.remaining() / 76) file.fail("squad count exceeds file");
  result.members.resize(count);
  for(auto &m : result.members) {
    m.pilot = file.integer<int16_t>();
    m.skill = file.integer<int16_t>();
    m.chassis = file.integer<int16_t>();
    auto const slots{file.integer<uint16_t>()};
    if(slots > 10 || slots * 4u + 68u > file.remaining()) file.fail("squad slot count exceeds file");
    m.weapons.resize(slots);
    m.ammunition.resize(slots);
    for(auto &v : m.weapons) v = file.integer<int16_t>();
    for(auto &v : m.ammunition) v = file.integer<int16_t>();
    m.retained = file.integer<int16_t>();
    for(auto &v : m.condition) v = file.integer<int16_t>();
  }
  if(file.remaining()) {
    auto const length{file.integer<uint16_t>()};
    if(length != 33) file.fail("invalid squad unlock trailer");
    auto const unlocked{file.take(length)};
    result.unlocked.assign(unlocked.begin(), unlocked.end());
  }
  file.require_end();
  return result;
}

auto write_squad(squad_data const &squad)->std::vector<uint8_t> {
  if(squad.members.empty() || squad.members.size() > 4 || squad.player < 0 || static_cast<size_t>(squad.player) >= squad.members.size() || (!squad.unlocked.empty() && squad.unlocked.size() != 33)) throw std::invalid_argument{"squad exceeds original count range"};
  binary_writer file;
  file.integer(squad.player);
  file.integer<uint16_t>(squad.members.size());
  for(auto const &m : squad.members) {
    if(m.weapons.size() > 10 || m.ammunition.size() != m.weapons.size()) throw std::invalid_argument{"invalid squad weapon slots"};
    file.integer(m.pilot);
    file.integer(m.skill);
    file.integer(m.chassis);
    file.integer<uint16_t>(m.weapons.size());
    for(auto v : m.weapons) file.integer(v);
    for(auto v : m.ammunition) file.integer(v);
    file.integer(m.retained);
    for(auto v : m.condition) file.integer(v);
  }
  if(!squad.unlocked.empty()) {
    file.integer<uint16_t>(squad.unlocked.size());
    file.append(squad.unlocked);
  }
  return file.take();
}

} // namespace earthsiege2

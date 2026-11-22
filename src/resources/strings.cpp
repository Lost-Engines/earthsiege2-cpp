#include "strings.h"

namespace earthsiege2 {

auto read_indexed_strings(bytes source)->std::vector<std::string> {
  /// Keep original CP437 character bytes for the game's indexed bitmap fonts.
  binary_reader file{source, "indexed strings"};
  auto const count{file.integer<uint32_t>()};
  auto const size{file.integer<uint32_t>()};
  if(count > file.remaining() / 2) file.fail("invalid string count");
  binary_reader offsets{file.take(count * 2), "string offsets"};
  auto const pool{file.take(size)};
  file.require_end();
  std::vector<std::string> result;
  for(uint32_t i{0}; i < count; ++i) {
    binary_reader string{pool, "string pool"};
    string.seek(offsets.integer<uint16_t>());
    result.push_back(string.cstring());
  }
  return result;
}

auto read_string_groups(bytes source)->std::vector<std::vector<attributed_string>> {
  binary_reader file{source, "string groups"};
  auto const extent{file.integer<uint32_t>()};
  if(extent != file.remaining()) file.fail("invalid string group extent");
  std::vector<std::vector<attributed_string>> result;
  while(file.remaining()) {
    auto const count{file.integer<uint16_t>()};
    std::vector<attributed_string> group;
    for(unsigned int i{0}; i < count; ++i) {
      binary_reader string{file.take(file.integer<uint16_t>()), "attributed string"};
      auto text{string.cstring()};
      string.require_end();
      auto const attributes{file.take(file.integer<uint8_t>())};
      group.push_back({std::move(text), {attributes.begin(), attributes.end()}});
    }
    result.push_back(std::move(group));
  }
  return result;
}

} // namespace earthsiege2

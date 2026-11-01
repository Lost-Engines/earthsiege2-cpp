#pragma once
#include <string>
#include <vector>
#include "resources/binary_reader.h"

namespace earthsiege2 {

struct attributed_string {
  std::string text;
  std::vector<uint8_t> attributes;
};

auto read_indexed_strings(bytes source)->std::vector<std::string>;
auto read_string_groups(bytes source)->std::vector<std::vector<attributed_string>>;

} // namespace earthsiege2

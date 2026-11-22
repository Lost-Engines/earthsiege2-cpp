#pragma once
#include <bit>
#include <concepts>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <vector>
#include "resources/binary_reader.h"

namespace earthsiege2 {

class binary_writer {
private:
  std::vector<uint8_t> data;

public:
  template<std::integral T>
  void integer(T value) {
    auto const word{std::bit_cast<std::make_unsigned_t<T>>(value)};
    for(unsigned int i{0}; i < sizeof(T); ++i) data.push_back(static_cast<uint8_t>(word >> (i * 8)));
  }

  void append(bytes input) {
    data.insert(data.end(), input.begin(), input.end());
  }

  void string(std::string_view value) {
    data.insert(data.end(), value.begin(), value.end());
    data.push_back(0);
  }

  auto take()->std::vector<uint8_t> {
    return std::move(data);
  }
};

} // namespace earthsiege2

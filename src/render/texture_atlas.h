#pragma once
#include <array>
#include <span>
#include <vector>
#include "resources/artwork.h"

namespace earthsiege2 {

struct texture_descriptor {
  int32_t left{0};
  int32_t top{0};
  int32_t right{0};
  int32_t bottom{0};
  uint16_t page{0};
  bool transparent{false};
};

class texture_atlas {
private:
  struct page_state {
    std::array<int, 256> left{};
    std::array<int, 256> available;
    std::array<uint8_t, 65536> pixels{};
    page_state();
  };
  std::vector<page_state> storage;
  auto place(bitmap const &image)->texture_descriptor;

public:
  auto add(std::span<bitmap const> images)->std::vector<texture_descriptor>;
  auto page(size_t index) const->bytes;
  auto size() const->size_t;
};

} // namespace earthsiege2

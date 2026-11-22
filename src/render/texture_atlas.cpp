#include "texture_atlas.h"
#include <algorithm>
#include <stdexcept>

namespace earthsiege2 {

texture_atlas::page_state::page_state() {
  available.fill(256);
}

auto texture_atlas::place(bitmap const &image)->texture_descriptor {
  int const width{static_cast<int>(image.width)};
  int const height{static_cast<int>(image.height)};
  if(width <= 0 || height <= 0 || width > 256 || height > 256 || image.pixels.size() != image.width * image.height) throw std::invalid_argument{"bitmap cannot fit an original texture page"};
  for(size_t index{0};; ++index) {
    if(index == storage.size()) storage.emplace_back();
    if(index > 65535) throw std::overflow_error{"texture page index overflow"};
    auto &p{storage[index]};
    for(int y{0}; y <= 256 - height; ++y) {
      if(width > p.available[y]) continue;
      bool left{true};
      bool right{true};
      int const end{p.left[y] + p.available[y]};
      for(int row{y}; row < y + height; ++row) {
        if(p.left[row] != p.left[y] || width > p.available[row]) left = false;
        if(p.left[row] + p.available[row] != end || width > p.available[row]) right = false;
      }
      if(!left && !right) continue;
      int const x{left ? p.left[y] : end - width};
      bool transparent{false};
      for(int row{0}; row < height; ++row) {
        if(left) p.left[y + row] += width;
        p.available[y + row] -= width;
        for(int column{0}; column < width; ++column) {
          auto const value{image.pixels[static_cast<size_t>(row * width + column)]};
          p.pixels[static_cast<size_t>((y + row) * 256 + x + column)] = value;
          transparent |= value == 0;
        }
      }
      return {x, y, x + width - 1, y + height - 1, static_cast<uint16_t>(index), transparent};
    }
  }
}

auto texture_atlas::add(std::span<bitmap const> images)->std::vector<texture_descriptor> {
  // The original scans remaining frame sizes, but does not use that maximum:
  // the placement call still takes frames in their file order.
  std::vector<texture_descriptor> result;
  result.reserve(images.size());
  for(auto const &image : images) result.push_back(place(image));
  return result;
}

auto texture_atlas::page(size_t index) const->bytes {
  return storage.at(index).pixels;
}

auto texture_atlas::size() const->size_t {
  return storage.size();
}

} // namespace earthsiege2

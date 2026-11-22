#include "framebuffer.h"
#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace earthsiege2 {

auto rectangle::contains(int x, int y) const->bool {
  return x >= left && x <= right && y >= top && y <= bottom;
}

framebuffer::framebuffer(int width, int height, int pitch) :
  raster_width{width},
  raster_height{height},
  linear_pitch{pitch ? pitch : width} {
  if(width <= 0 || height <= 0 || width > 8192 || height > 8192) throw std::runtime_error{"invalid framebuffer dimensions"};
  if(linear_pitch < width || linear_pitch > 16384) throw std::runtime_error{"invalid framebuffer pitch"};
  raster.resize(static_cast<size_t>(width) * height);
  clipping = {0, 0, width - 1, height - 1};
}

auto framebuffer::width() const->int {
  return raster_width;
}

auto framebuffer::height() const->int {
  return raster_height;
}

auto framebuffer::pixels() const->std::span<uint8_t const> {
  return raster;
}

auto framebuffer::pixels()->std::span<uint8_t> {
  return raster;
}

auto framebuffer::clip() const->rectangle {
  return clipping;
}

void framebuffer::clip(rectangle area) {
  clipping = {std::max(0, area.left), std::max(0, area.top),
              std::min(raster_width - 1, area.right), std::min(raster_height - 1, area.bottom)};
}

void framebuffer::mask(std::span<uint8_t const> value) {
  if(!value.empty() && value.size() != raster.size()) {
    throw std::runtime_error{"raster mask dimensions differ"};
  }
  write_mask = value;
}

void framebuffer::clear(uint8_t colour) {
  std::ranges::fill(raster, colour);
}

void framebuffer::pixel(int x, int y, uint8_t colour) {
  if(clipping.contains(x, y) && (write_mask.empty() || write_mask[size_t(y) * raster_width + x])) {
    raster[size_t(y) * raster_width + x] = colour;
  }
}

void framebuffer::linear_pixel(int x, int y, uint8_t colour) {
  auto const address{static_cast<int64_t>(y) * linear_pitch + x};
  if(address < 0 || address >= static_cast<int64_t>(linear_pitch) * raster_height) return;
  auto const column{address % linear_pitch};
  auto const row{address / linear_pitch};
  if(column < raster_width && (write_mask.empty() || write_mask[size_t(row) * raster_width + column])) {
    raster[size_t(row) * raster_width + column] = colour;
  }
}

void framebuffer::fill(rectangle area, uint8_t colour) {
  /// Original UI rectangles include their right and bottom edges.
  int const left{std::max(clipping.left, area.left)};
  int const right{std::min(clipping.right, area.right)};
  if(left > right) return;
  for(int y{std::max(clipping.top, area.top)}; y <= std::min(clipping.bottom, area.bottom); ++y) {
    if(write_mask.empty()) {
      std::fill_n(raster.begin() + size_t(y) * raster_width + left, right - left + 1, colour);
    } else {
      for(int x = left; x <= right; ++x) {
        if(write_mask[size_t(y) * raster_width + x]) {
          raster[size_t(y) * raster_width + x] = colour;
        }
      }
    }
  }
}

void framebuffer::image(bitmap const &source, int x, int y, bool transparent, bool flip) {
  for(int row{std::max(0, -y)}; row < std::min(static_cast<int>(source.height), raster_height - y); ++row) {
    for(int column{std::max(0, -x)}; column < std::min(static_cast<int>(source.width), raster_width - x); ++column) {
      auto const value{source.pixels[static_cast<size_t>(row) * source.width + (flip ? source.width - column - 1 : column)]};
      if(!transparent || value) pixel(x + column, y + row, value);
    }
  }
}

void framebuffer::text(font const &face, std::string_view value, int x, int baseline, int colour) {
  /// Font y is the ink baseline, not the top of the glyph's padded raster.
  int const top{baseline - face.ink_height};
  for(unsigned char const character : value) {
    if(!face.glyphs[character]) continue;
    auto const &glyph{*face.glyphs[character]};
    for(unsigned int row{0}; row < face.height; ++row) {
      for(unsigned int column{0}; column < glyph.width; ++column) {
        auto const ink{glyph.pixels[row * glyph.width + column]};
        if(ink) pixel(x + static_cast<int>(column), top + static_cast<int>(row), colour < 0 ? ink : static_cast<uint8_t>(colour));
      }
    }
    x += static_cast<int>(glyph.width);
  }
}

void framebuffer::save(std::filesystem::path const &path, palette const &colours) const {
  std::ofstream file{path, std::ios::binary};
  if(!file) throw std::runtime_error{"cannot create screenshot: " + path.string()};
  file << "P6\n" << raster_width << ' ' << raster_height << "\n255\n";
  for(auto const value : raster) {
    auto const rgb{colours.colours[value]};
    char const sample[]{static_cast<char>(rgb >> 16), static_cast<char>(rgb >> 8), static_cast<char>(rgb)};
    file.write(sample, 3);
  }
  if(!file) throw std::runtime_error{"cannot write screenshot: " + path.string()};
}

} // namespace earthsiege2

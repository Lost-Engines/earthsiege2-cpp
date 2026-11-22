#pragma once
#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>
#include "resources/artwork.h"

namespace earthsiege2 {

struct rectangle {
  int left{0};
  int top{0};
  int right{0};
  int bottom{0};
  auto contains(int x, int y) const->bool;
};

// Native mode-2 clipping retains rectangles separately from scanline blocks.
struct raster_regions {
  std::vector<rectangle> rectangles;
  std::vector<uint8_t> spans;
  std::vector<uint8_t> polygons;
  std::vector<uint8_t> all;
};

class framebuffer {
private:
  int raster_width;
  int raster_height;
  int linear_pitch;
  std::vector<uint8_t> raster;
  rectangle clipping;
  std::span<uint8_t const> write_mask;

public:
  explicit framebuffer(int width = 640, int height = 480, int pitch = 0);
  auto width() const->int;
  auto height() const->int;
  auto pixels() const->std::span<uint8_t const>;
  auto pixels()->std::span<uint8_t>;
  auto clip() const->rectangle;
  void clip(rectangle area);
  auto mask() const->std::span<uint8_t const> {
    return write_mask;
  }
  void mask(std::span<uint8_t const> value);
  void clear(uint8_t colour = 0);
  void pixel(int x, int y, uint8_t colour);
  // Native span addressing can reach row padding beyond the visible canvas.
  void linear_pixel(int x, int y, uint8_t colour);
  void fill(rectangle area, uint8_t colour);
  void image(bitmap const &source, int x, int y, bool transparent = false, bool flip = false);
  void text(font const &face, std::string_view value, int x, int baseline, int colour = -1);
  void save(std::filesystem::path const &path, palette const &colours) const;
};

} // namespace earthsiege2

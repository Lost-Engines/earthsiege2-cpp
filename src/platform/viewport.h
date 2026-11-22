#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace earthsiege2 {

/// One transform for presentation, mouse input and cursor warps, including HiDPI.
struct viewport {
  int x{0};
  int y{0};
  int width{1};
  int height{1};

  int canvas_width{640};
  int canvas_height{480};

  static auto fit(int const width, int const height, int const cw = 640, int const ch = 480)->viewport {
    double const available{std::min(width / static_cast<double>(cw), height / static_cast<double>(ch))};
    double const scale{available >= 1 ? std::floor(available) : available};
    int const w{std::max(1, static_cast<int>(cw * scale))};
    int const h{std::max(1, static_cast<int>(ch * scale))};
    return {(width - w) / 2, (height - h) / 2, w, h, cw, ch};
  }

  auto logical(double const px, double const py, int const window_width, int const window_height,
               int const buffer_width, int const buffer_height) const->std::array<int, 2> {
    if(window_width <= 0 || window_height <= 0) return {-1, -1};
    return {static_cast<int>(std::floor((px * buffer_width / window_width - x) * canvas_width / width)),
            static_cast<int>(std::floor((py * buffer_height / window_height - y) * canvas_height / height))};
  }

  auto relative(double const dx, double const dy, int const window_width, int const window_height,
                int const buffer_width, int const buffer_height) const->std::array<double, 2> {
    if(window_width <= 0 || window_height <= 0) return {};
    return {dx * buffer_width / window_width * canvas_width / width,
            dy * buffer_height / window_height * canvas_height / height};
  }

  auto cursor(int const px, int const py, int const window_width, int const window_height,
              int const buffer_width, int const buffer_height) const->std::array<double, 2> {
    return {(x + (px + 0.5) * width / canvas_width) * window_width / std::max(1.0, static_cast<double>(buffer_width)),
            (y + (py + 0.5) * height / canvas_height) * window_height / std::max(1.0, static_cast<double>(buffer_height))};
  }
};

} // namespace earthsiege2

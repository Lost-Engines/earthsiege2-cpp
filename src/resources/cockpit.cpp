#include "cockpit.h"
#include <algorithm>
namespace earthsiege2 {
auto cockpit_layout::rect(size_t offset, int scale) const->rectangle {
  auto i = offset / 4;
  return {words.at(i) * scale, words.at(i + 1) * scale, words.at(i + 2) * scale, words.at(i + 3) * scale};
}
auto cockpit_layout::point(size_t offset, int scale) const->vec2<int32_t> {
  return {words.at(offset / 4) * scale, words.at(offset / 4 + 1) * scale};
}
auto read_cockpit_layout(bytes gauges, bytes views)->cockpit_layout {
  cockpit_layout out;
  binary_reader g{gauges, "cockpit gauges"};
  binary_reader v{views, "cockpit views"};
  for(auto &x : out.words) {
    x = g.integer<int32_t>();
  }
  g.require_end();
  if(v.integer<uint32_t>() != out.views.size()) {
    v.fail("expected four cockpit views");
  }
  for(auto &view : out.views) {
    view.viewport = {v.integer<int32_t>(), v.integer<int32_t>(), v.integer<int32_t>(), v.integer<int32_t>()};
    view.centre = {-v.integer<int32_t>(), -v.integer<int32_t>()};
    view.origin = {v.integer<int32_t>(), v.integer<int32_t>()};
  }
  v.require_end();
  return out;
}
auto read_cockpit_regions(bytes source, int width, int height)->raster_regions {
  if(width <= 0 || height <= 0) {
    throw std::runtime_error{"invalid cockpit canvas"};
  }
  raster_regions regions;
  std::vector<uint8_t> mask(size_t(width) * height);
  binary_reader r{source, "cockpit clipping regions"};
  auto span{[&](int y, int a, int b){
    a = std::max(0, a);
    b = std::min(width - 1, b);
    if(y >= 0 && y < height && a <= b) {
      std::fill(mask.begin() + size_t(y) * width + a, mask.begin() + size_t(y) * width + b + 1, 1);
    }
  }};
  auto rectangles = r.integer<uint16_t>();
  for(unsigned i{0}; i < rectangles; ++i) {
    auto y0 = r.integer<int16_t>(), y1 = r.integer<int16_t>(), x = r.integer<int16_t>(),
         length = r.integer<int16_t>();
    regions.rectangles.push_back({x, y0, length, y1});
  }
  auto blocks = r.integer<uint16_t>();
  for(unsigned i{0}; i < blocks; ++i) {
    auto y = r.integer<int16_t>();
    auto count = r.integer<int16_t>();
    if(count < 0) {
      r.fail("negative row count");
    }
    for(int j{0}; j < count; ++j) {
      auto a = r.integer<int16_t>();
      auto b = r.integer<int16_t>();
      span(y + j, a, b);
    }
  }
  if(r.integer<uint16_t>()) {
    r.fail("nonzero clipping sentinel");
  }
  r.require_end();
  regions.spans = mask;
  for(auto r : regions.rectangles) {
    for(int y = r.top; y <= r.bottom; ++y) {
      span(y, r.left, r.left + r.right - 1);
    }
  }
  regions.polygons = mask;
  mask = regions.spans;
  for(auto r : regions.rectangles) {
    for(int y = r.top; y <= r.bottom; ++y) {
      span(y, r.left, r.right);
    }
  }
  regions.all = std::move(mask);
  return regions;
}
auto read_cockpit_mask(bytes source, int width, int height)->std::vector<uint8_t> {
  return read_cockpit_regions(source, width, height).polygons;
}
} // namespace earthsiege2

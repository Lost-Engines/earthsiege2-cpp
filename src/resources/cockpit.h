#pragma once
#include "render/framebuffer.h"
#include "resources/model.h"
#include "resources/resource_store.h"
namespace earthsiege2 {
struct cockpit_view_geometry {
  rectangle viewport;
  vec2<int32_t> centre{};
  vec2<int32_t> origin{};
};
struct cockpit_layout {
  std::array<int32_t, 425> words{};
  std::array<cockpit_view_geometry, 4> views;
  auto rect(size_t byte_offset, int scale = 2) const->rectangle;
  auto point(size_t byte_offset, int scale = 2) const->vec2<int32_t>;
};
auto read_cockpit_layout(bytes gauges, bytes views)->cockpit_layout;
auto read_cockpit_regions(bytes source, int width, int height)->raster_regions;
auto read_cockpit_mask(bytes source, int width, int height)->std::vector<uint8_t>;
} // namespace earthsiege2

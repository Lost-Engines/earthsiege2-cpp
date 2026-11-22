#include "environment.h"
#include <algorithm>
#include <stdexcept>
#include "render/polygon_raster.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"

namespace earthsiege2 {

void draw_sky(framebuffer &target, world_settings const &world, sky_view const &view) {
  auto const &sky{world.sky};
  if(view.scale > 6 || view.projection_shift > 20 || sky[3] < 1) throw std::invalid_argument{"invalid sky projection"};
  auto const pitch{wrap_word(-static_cast<int>(view.pitch))};
  int const sine{model_cosine(view.roll - 16384)};
  int const cosine{model_cosine(view.roll)};
  int const x{cosine >> (6 - view.scale)};
  int const y{sine >> (6 - view.scale)};
  int const denominator{model_cosine(pitch) ? model_cosine(pitch) : 1};
  auto const delta{wrap_long(static_cast<int64_t>(model_cosine(pitch - 16384)) * (1 << view.projection_shift)) / denominator};
  auto const dx{wrap_long(static_cast<int64_t>(delta) * -y) >> (8 + view.scale)};
  auto const dy{wrap_long(static_cast<int64_t>(delta) * x) >> (8 + view.scale)};
  vec2<int32_t> a{-x + dx + view.centre[0], view.centre[1] - (-y + dy) + sky[7]};
  vec2<int32_t> b{x + dx + view.centre[0], view.centre[1] - (y + dy) + sky[7]};
  vec2<int32_t> const difference{a[0] - b[0], a[1] - b[1]};
  bool const inverted{static_cast<uint16_t>(view.roll) > 16384 && static_cast<uint16_t>(view.roll) < 49152};
  if(view.origin[1]) {
    for(size_t i{0}; i < 2; ++i) {
      a[i] += difference[i];
      b[i] -= difference[i];
    }
  } else if(view.origin[0]) {
    if((view.origin[0] < 0) != inverted) {
      for(size_t i{0}; i < 2; ++i) a[i] += difference[i];
    } else {
      for(size_t i{0}; i < 2; ++i) b[i] -= difference[i];
    }
  }
  a[1] += sky[7] >> 1;
  b[1] += sky[7] >> 1;
  int colour{sky[1] + sky[3] - 1};
  int band_height{sky[2]};
  int half_width{sky[0] >> 1};
  auto saved_mask = target.mask();
  auto const rect{[&](rectangle r, int index){
    auto paint{[&](rectangle clip){
      target.fill({std::max(r.left, clip.left), std::max(r.top, clip.top),
                   std::min(r.right, clip.right), std::min(r.bottom, clip.bottom)}, uint8_t(index));
    }};
    if(view.regions) {
      target.mask(view.regions->spans);
    }
    paint(view.bounds);
    if(view.regions) {
      target.mask({});
      for(auto i = view.regions->rectangles.rbegin(); i != view.regions->rectangles.rend(); ++i) {
        paint(*i);
      }
    }
  }};
  auto const polygon{[&](std::vector<vec2<int32_t>> p, int index, bool reverse = false){
    if(reverse) std::ranges::reverse(p);
    if(view.regions) {
      target.mask(view.regions->spans);
    }
    draw_solid_polygon(target, p, view.bounds, uint8_t(index), polygon_winding::preserve);
    if(view.regions) {
      // Raster_DrawPolygon clips rectangular regions before edge generation.
      // Flattening them into a final mask changes the edge-rounding pixels.
      target.mask({});
      for(auto i = view.regions->rectangles.rbegin(); i != view.regions->rectangles.rend(); ++i) {
        draw_solid_polygon(target, p, *i, uint8_t(index), polygon_winding::preserve);
      }
    }
  }};
  if(!view.roll) {
    rectangle r{a[0], a[1], b[0], b[1]};
    int step{-half_width};
    for(int i{0}; i < sky[3] - 1; ++i) {
      r.left += step;
      r.top += step;
      step = band_height * -cosine >> 14;
      rect(r, colour--);
      r.bottom = r.top;
    }
    r.top = view.bounds.top;
    if(r.top <= r.bottom) rect(r, colour);
  } else {
    int step_x{-sine * band_height >> 14};
    int step_y{-cosine * band_height >> 14};
    std::array<vec2<int32_t>, 2> previous{{{a[0] - 2 * step_x, a[1] - 2 * step_y}, {b[0] - 2 * step_x, b[1] - 2 * step_y}}};
    for(int i{0}; i < sky[3] - 1; ++i) {
      step_x = -sine * band_height * i >> 14;
      step_y = (half_width + (i - 1) * band_height) * -cosine >> 14;
      std::array<vec2<int32_t>, 2> far{{{a[0] + step_x, a[1] + step_y}, {b[0] + step_x, b[1] + step_y}}};
      polygon({previous[0], previous[1], far[1], far[0]}, colour--, true);
      previous = far;
    }
    step_x = -sine * 5000 >> 14;
    step_y = -cosine * 5000 >> 14;
    polygon({previous[0], previous[1], {previous[0][0] + step_x, previous[0][1] + step_y}, {previous[1][0] + step_x, previous[1][1] + step_y}}, colour, true);
  }
  ++a[1];
  ++b[1];
  colour = sky[1] + sky[3] - 1;
  if(!view.roll) {
    if(a[1] <= view.bounds.bottom) rect({a[0], a[1], b[0], view.bounds.bottom}, colour);
  } else {
    auto const &bounds{view.bounds};
    std::vector<vec2<int32_t>> p{a, b};
    if(a[1] < b[1]) {
      if(bounds.right < b[0]) p.push_back({bounds.right, bounds.bottom});
      p.push_back({bounds.left, bounds.bottom});
      if(bounds.left < a[0]) p.push_back({bounds.left, bounds.top});
    } else {
      if(bounds.right > b[0]) p.push_back({bounds.right, bounds.top});
      p.push_back({bounds.right, bounds.bottom});
      if(bounds.left > a[0]) p.push_back({bounds.left, bounds.bottom});
    }
    polygon(p, colour);
  }
  target.mask(saved_mask);
}

auto palette_ranges(world_settings const &world)->std::vector<std::vector<vec2<int16_t>>> {
  std::vector<std::vector<vec2<int16_t>>> result;
  if(world.ramp_rows < 2 || world.first_ranges.size() != world.last_ranges.size()) throw std::invalid_argument{"invalid world palette ranges"};
  for(size_t c{0}; c < world.first_ranges.size(); ++c) {
    auto const [a, n]{world.first_ranges[c]};
    auto const [b, m]{world.last_ranges[c]};
    int const z{a + n - 1};
    int const q{b + m - 1};
    int16_t const da{wrap_word((b - a + 1) * 256 / (world.ramp_rows - 1))};
    int16_t const dz{wrap_word((q - z + 1) * 256 / (world.ramp_rows - 1))};
    std::vector<vec2<int16_t>> column;
    for(int i{0}; i < world.ramp_rows - 1; ++i) {
      auto const start{wrap_word(a + ((i * da) >> 8))};
      column.push_back({start, wrap_word(z + ((i * dz) >> 8) - start + 1)});
    }
    column.push_back({b, m});
    result.push_back(std::move(column));
  }
  return result;
}

auto fog_slice(int32_t distance, int32_t visibility, unsigned int slices)->unsigned int {
  if(visibility <= 0 || !slices) throw std::invalid_argument{"invalid fog range"};
  distance = std::min(distance, visibility);
  if(distance <= visibility / 2) return 0;
  int64_t const fraction{std::min<int64_t>((static_cast<int64_t>(distance) - visibility / 2) * 2 * 65536 / visibility, 65536)};
  return static_cast<unsigned int>(fraction * (slices - 1) >> 16);
}

} // namespace earthsiege2

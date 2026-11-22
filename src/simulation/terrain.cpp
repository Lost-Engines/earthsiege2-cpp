#include "terrain.h"
#include <algorithm>
#include <bit>
#include <stdexcept>
#include "render/model_lighting.h"
#include "simulation/fixed_math.h"

namespace earthsiege2 {
namespace {

auto normalise(vec3<int32_t> value)->vec3<int16_t> {
  while(wrap_word(fast_distance(value)) >= 32001) {
    for(auto &v : value) v >>= 1;
  }
  auto const magnitude{wrap_word(fast_distance(value))};
  if(!magnitude) throw std::runtime_error{"zero terrain normal"};
  auto const factor{(2048 * 65536) / magnitude};
  vec3<int16_t> result;
  for(size_t i{0}; i < 3; ++i) result[i] = wrap_word(fixed_multiply(value[i], factor, 16));
  return result;
}

} // anonymous namespace

terrain::terrain(bytes header, bitmap const &heights, std::span<terrain_material const> materials, random_state &random)
  :
  columns{heights.width},
    rows{heights.height},
    cells(static_cast<size_t>(columns) * rows),
    marks(cells.size()) {
  binary_reader file{header, "terrain header"};
  for(auto &v : declared) v = file.integer<int32_t>();
  shift = file.integer<uint32_t>();
  scale = file.integer<int32_t>();
  file.require_end();
  if(!std::has_single_bit(columns) || !std::has_single_bit(rows) || shift < 1 || shift > 20 || scale <= 0 || materials.empty()) throw std::invalid_argument{"invalid terrain dimensions"};
  int const block_shift{21 - materials[0].block_shift - static_cast<int>(shift)};
  if(block_shift < 0 || block_shift > 20) throw std::invalid_argument{"invalid terrain material block"};
  unsigned int const block{1u << block_shift};
  if(block > columns || block > rows) throw std::invalid_argument{"terrain block exceeds dimensions"};
  for(unsigned int y{0}; y < rows; ++y) {
    for(unsigned int x{0}; x < columns; ++x) {
      auto const h{heights.pixels.at((rows - y - 1) * columns + x)};
      cells[y * columns + x].height = h;
      highest = std::max(highest, static_cast<int32_t>(h) * scale);
    }
  }
  for(unsigned int image_y{0}; image_y < rows; image_y += block) {
    for(unsigned int x{0}; x < columns; x += block) {
      uint8_t const material{static_cast<uint8_t>((static_cast<uint16_t>(random.next()) & 4095) < 0x4ce)};
      for(unsigned int yy{rows - image_y - block}; yy < rows - image_y; ++yy) {
        for(unsigned int xx{x}; xx < x + block; ++xx) cells[yy * columns + xx].material = material;
      }
    }
  }
  rebuild_surfaces();
}

void terrain::rebuild_surfaces() {
  std::array<light, 1> const sun{default_world_light()};
  for(unsigned int y{0}; y < rows; ++y) {
    for(unsigned int x{0}; x < columns; ++x) {
      auto &c{cells[y * columns + x]};
      c.diagonal = 0;
      c.near_normal = c.far_normal = {0, 0, 2048};
      if(x + 1 < columns && y + 1 < rows) {
        int const a{c.height};
        int const b{cell(x + 1, y).height};
        int const d{cell(x + 1, y + 1).height};
        int const e{cell(x, y + 1).height};
        auto const delta{a + d - b - e};
        c.diagonal = delta == 0 ? 1 : delta < 0 ? 2 : 0;
        int const vertical{(1 << shift) / scale * 2};
        c.near_normal = normalise({(delta < 0 ? e - d : a - b) * 2, (a - e) * 2, vertical});
        c.far_normal = normalise({(delta < 0 ? a - b : e - d) * 2, (b - d) * 2, vertical});
      }
      c.near_shade = static_cast<uint8_t>(light_intensity(sun, {}, c.near_normal, lighting_surface::terrain));
      c.far_shade = static_cast<uint8_t>(light_intensity(sun, {}, c.far_normal, lighting_surface::terrain));
    }
  }
}

void terrain::mark_footprint(vec2<int32_t> const &position, int16_t radius) {
  auto const mark{[&](int x, int y){
    if(valid(x, y)) marks[y * columns + x] |= 1;
  }};
  auto const [px, py]{position};
  mark(px >> shift, py >> shift);
  for(int y{(py - radius) >> shift}; y <= (py + radius) >> shift; ++y) {
    for(int x{(px - radius) >> shift}; x <= (px + radius) >> shift; ++x) {
      if(fast_distance({wrap_long(static_cast<int64_t>(x) * (1 << shift) - px), wrap_long(static_cast<int64_t>(y) * (1 << shift) - py), 0}) <= radius) {
        mark(x, y);
        mark(x - 1, y);
        mark(x, y - 1);
        mark(x - 1, y - 1);
      }
    }
  }
}

void terrain::paint_pad(vec2<int32_t> const &position, base_formation const &formation, std::span<terrain_material const> materials) {
  if(formation.material < 0) return;
  if(static_cast<size_t>(formation.material) >= materials.size() || shift < 13) throw std::invalid_argument{"invalid pad material or cell shift"};
  auto const tile_shift{21 - materials[formation.material].block_shift};
  if(tile_shift < static_cast<int>(shift) || tile_shift > 30) throw std::invalid_argument{"invalid pad tile size"};
  auto const span{1 << (tile_shift - shift)};
  int const x0{(position[0] >> tile_shift) * span};
  int const y0{((position[1] >> tile_shift) + 1) * span - 1};
  for(unsigned int row{0}; row < formation.dimension; ++row) {
    for(unsigned int col{0}; col < formation.dimension; ++col) {
      int const x{x0 + static_cast<int>(col >> (shift - 13))};
      int const y{y0 - static_cast<int>(row >> (shift - 13))};
      if(!valid(x, y)) throw std::out_of_range{"formation pad is outside the terrain"};
      cells[y * columns + x].material = formation.material;
      if(formation.mask.at(row * formation.dimension + col)) marks[y * columns + x] |= 1;
    }
  }
}

void terrain::flatten() {
  std::vector<bool> visited(cells.size());
  for(unsigned int y{0}; y < rows; ++y) {
    for(unsigned int x{0}; x < columns; ++x) {
      auto const index{y * columns + x};
      if(!(marks[index] & 1) || visited[index]) continue;
      std::vector<vec2<int32_t>> region{{static_cast<int32_t>(x), static_cast<int32_t>(y)}};
      visited[index] = true;
      int64_t sum{0};
      for(size_t next{0}; next < region.size(); ++next) {
        auto const [a, b]{region[next]};
        sum += cell(a, b).height;
        for(int dy{-1}; dy <= 1; ++dy) {
          for(int dx{-1}; dx <= 1; ++dx) {
            int const nx{a + dx};
            int const ny{b + dy};
            if(!valid(nx, ny)) continue;
            auto const neighbour{ny * columns + nx};
            if(!visited[neighbour] && (marks[neighbour] & 1)) {
              visited[neighbour] = true;
              region.push_back({nx, ny});
            }
          }
        }
      }
      uint8_t const average{static_cast<uint8_t>(sum / region.size())};
      for(auto const &p : region) {
        for(int dy{0}; dy < 2; ++dy) {
          for(int dx{0}; dx < 2; ++dx) {
            if(valid(p[0] + dx, p[1] + dy)) cells[(p[1] + dy) * columns + p[0] + dx].height = average;
          }
        }
      }
    }
  }
  rebuild_surfaces();
}

auto terrain::width() const->unsigned int {
  return columns;
}
auto terrain::height() const->unsigned int {
  return rows;
}
auto terrain::cell_shift() const->unsigned int {
  return shift;
}
auto terrain::height_scale() const->int32_t {
  return scale;
}
auto terrain::highest_height() const->int32_t {
  return highest;
}
auto terrain::valid(int x, int y) const->bool {
  return x >= 0 && y >= 0 && static_cast<unsigned int>(x) < columns && static_cast<unsigned int>(y) < rows;
}
auto terrain::cell(unsigned int x, unsigned int y) const->terrain_cell const & {
  if(x >= columns || y >= rows) throw std::out_of_range{"terrain cell"};
  return cells.at(y * columns + x);
}
auto terrain::surface_data() const->std::span<terrain_cell const> {
  return cells;
}
auto terrain::footprint_marks() const->bytes {
  return marks;
}

auto terrain::height_at(int32_t x, int32_t y) const->int32_t {
  int const cx{x >> shift};
  int const cy{y >> shift};
  if(!valid(cx, cy)) return 0;
  size_t const a{static_cast<size_t>(cy) * columns + cx};
  size_t const b{a + 1};
  size_t const c{a + columns};
  size_t const d{c + 1};
  if(d >= cells.size()) return 0;                                              // The original checks flattened indices, including the last-column wrap.
  int const size{1 << shift};
  int const fx{x - cx * size};
  int const fy{y - cy * size};
  int32_t const ha{cells[a].height * scale};
  int32_t const hb{cells[b].height * scale};
  int32_t const hc{cells[c].height * scale};
  int32_t const hd{cells[d].height * scale};
  auto const product{[&](int32_t h, int32_t f){return wrap_long(static_cast<int64_t>(h) * f) >> shift;}};
  if(cells[a].diagonal == 2) {
    if(fy < fx) return product(ha - hb, size - fx) + hb + product(hd - hb, fy);
    return product(ha - hc, size - fy) + hc + product(hd - hc, fx);
  }
  if(cells[a].diagonal == 0 && size - fx < fy) return product(hc - hd, size - fx) + hd + product(hb - hd, size - fy);
  return product(hb - ha, fx) + ha + product(hc - ha, fy);
}

} // namespace earthsiege2

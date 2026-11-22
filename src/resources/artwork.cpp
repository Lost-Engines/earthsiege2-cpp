#include "artwork.h"
#include <algorithm>
#include <limits>

namespace earthsiege2 {

namespace {

auto read_bitmap(binary_reader &file)->bitmap {
  auto const start{file.position()};
  auto const tag{file.integer<uint32_t>()};
  auto const size{file.integer<uint32_t>()};
  bitmap result{
    .width{},
    .height{file.integer<uint16_t>()},
    .flags{},
    .pixels{},
  };
  result.width = file.integer<uint16_t>();
  unsigned int bits{0};
  uint32_t amount{0};
  if(tag == 0x280000) {
    bits = file.integer<uint16_t>();
    result.flags = static_cast<uint8_t>(file.integer<uint16_t>());
    amount = file.integer<uint32_t>();
  } else if(tag == 0x28000e) {
    bits = file.integer<uint8_t>();
    result.flags = file.integer<uint8_t>();
    file.take(1);
    amount = file.integer<uint32_t>();
    file.take(2);
  } else {
    file.fail("unknown bitmap tag");
  }
  if(bits != 8 || !result.width || !result.height || amount != result.width * result.height) {
    file.fail("unsupported bitmap raster");
  }
  auto const raster{file.take(amount)};
  result.pixels.assign(raster.begin(), raster.end());
  size_t const end{start + 8 + size};
  if(file.position() > end) file.fail("bitmap exceeds tagged extent");
  // the legacy ICONS.DBA declares stale cached bytes beyond its complete raster
  if(end > file.position() + file.remaining()) {
    if(tag != 0x280000) file.fail("bitmap extent exceeds resource");
  } else {
    file.seek(end + ((end & 1) && end < file.position() + file.remaining() ? 1 : 0));
  }
  return result;
}

} // anonymous namespace

auto read_bitmaps(bytes data)->std::vector<bitmap> {
  /// Decode DBM, DBA and DCI objects, retaining complete indexed pixel data.
  binary_reader file{data, "bitmap resource"};
  auto const tag{file.integer<uint32_t>()};
  unsigned int count{1};
  if(tag == 0x280001) {
    file.take(4);
    count = file.integer<uint32_t>();
  } else if(tag == 0x28000b) {
    file.seek(16);
  } else {
    file.seek(0);
  }
  if(count > 10000) file.fail("excessive bitmap array count");
  std::vector<bitmap> result;
  result.reserve(count);
  for(unsigned int index{0}; index < count; ++index) result.push_back(read_bitmap(file));
  return result;
}

auto display_colour(std::array<uint8_t, 3> const &dac)->uint32_t {
  return 0xff000000u | (static_cast<uint32_t>(dac[0]) << 18)
    | (static_cast<uint32_t>(dac[1]) << 10) | (static_cast<uint32_t>(dac[2]) << 2);
}

auto read_palette(bytes data)->palette {
  /// Decode VGA DAC colours and the original discrete shade ramps.
  binary_reader file{data, "palette"};
  auto const tag{file.integer<uint32_t>()};
  if(tag != 0x28000f && tag != 0x280002) file.fail("unknown palette tag");
  file.take(4);
  auto const count{file.integer<uint32_t>()};
  if(count > 256) file.fail("excessive palette colours");
  palette result;
  for(unsigned int index{0}; index < count; ++index) {
    unsigned int const red{file.integer<uint8_t>()};
    unsigned int const green{file.integer<uint8_t>()};
    unsigned int const blue{file.integer<uint8_t>()};
    file.take(1);
    if(red > 63 || green > 63 || blue > 63) file.fail("colour exceeds VGA DAC range");
    result.dac_colours[index] = {static_cast<uint8_t>(red), static_cast<uint8_t>(green), static_cast<uint8_t>(blue)};
    result.colours[index] = display_colour(result.dac_colours[index]);
  }
  if(file.remaining()) {
    auto const ramps{file.integer<uint32_t>()};
    if(ramps > 256) file.fail("excessive palette ramps");
    for(unsigned int index{0}; index < ramps; ++index) {
      auto const length{file.integer<uint16_t>()};
      std::vector<uint16_t> ramp;
      ramp.reserve(length);
      for(unsigned int level{0}; level < length; ++level) ramp.push_back(file.integer<uint16_t>());
      result.shade_ramps.push_back(std::move(ramp));
    }
  }
  file.require_end();
  return result;
}

auto read_font(bytes data)->font {
  /// ES2 fonts carry independent glyph counts, variable advances and sparse character maps.
  binary_reader file{data, "font"};
  if(file.integer<uint32_t>() != 0x280005) file.fail("unknown font tag");
  if(file.integer<uint32_t>() != data.size() - 8) file.fail("invalid font extent");
  auto const count{file.integer<int16_t>()};
  auto const mapping{file.integer<int16_t>()};
  auto const first{file.integer<int16_t>()};
  auto const height{file.integer<int16_t>()};
  auto const fixed_width{file.integer<int16_t>()};
  auto const second_height{file.integer<int16_t>()};
  auto const baseline{file.integer<int16_t>()};
  auto const bits{file.integer<int16_t>()};
  file.take(2);
  auto const ink_height{file.integer<int16_t>()};
  auto const array_count{file.integer<int16_t>()};
  if(count < 0 || count > 256 || mapping < 0 || mapping > 256 || height <= 0 || height > 256
      || second_height != height || bits != 8 || array_count != 0 || first < -1
      || first > 255 || fixed_width < -1 || fixed_width > 256) file.fail("unsupported font layout");
  auto const pool{file.take(file.integer<uint32_t>())};
  std::vector<uint32_t> offsets;
  for(int i{0}; i < count; ++i) offsets.push_back(file.integer<uint32_t>());
  std::vector<unsigned int> widths;
  for(int i{0}; i < count; ++i) widths.push_back(fixed_width == -1 ? file.integer<uint8_t>() : fixed_width);
  auto const length{first == -1 ? mapping : count};
  font result{
    .height{static_cast<unsigned int>(height)},
    .baseline{baseline},
    .ink_height{ink_height},
    .glyphs{}
  };
  for(int i{0}; i < length; ++i) {
    auto const index{first == -1 ? file.integer<int16_t>() : i};
    if(index == -1) continue;
    auto const code{i + (first < 0 ? 0 : first)};
    if(index < 0 || index >= count || code >= 256) file.fail("invalid character mapping");
    auto const offset{offsets[index]};
    size_t const amount{widths[index] * result.height};
    if(offset > pool.size() || amount > pool.size() - offset) file.fail("glyph outside font raster");
    auto const raster{pool.subspan(offset, amount)};
    result.glyphs[code] = glyph{
      .width{widths[index]},
      .pixels{raster.begin(), raster.end()}
    };
  }
  file.require_end();
  return result;
}

auto font::text_width(std::string_view text) const->int {
  int width{0};
  for(unsigned char const character : text) {
    if(glyphs[character]) width += static_cast<int>(glyphs[character]->width);
  }
  return width;
}

} // namespace earthsiege2

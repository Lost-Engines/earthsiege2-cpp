#include "cockpit_renderer.h"
#include <algorithm>
namespace earthsiege2 {
auto draw_energy_meter(framebuffer &frame, rectangle r, int value, int range, bool repaint,
                       std::array<uint8_t, 3> colours)->int {
  if(!range) {
    throw std::runtime_error{"zero energy gauge range"};
  }
  int span = (int64_t(r.right - r.left) * 65536) / range;
  int distance = int64_t(value) * span >> 16;
  int position = span > 0 ? r.left + distance : r.right - distance;
  for(int y = std::max(r.top, 0); y <= std::min(r.bottom, frame.height() - 1); ++y) {
    for(int x = std::max(r.left, 0); x <= std::min(r.right, frame.width() - 1); ++x) {
      frame.pixel(x, y, (span > 0 || repaint ? x <= position : x >= position) ? colours[1 + (x & 1)] : colours[0]);
    }
  }
  return position;
}
auto throttle_bottom(rectangle track, int height, int value)->int {
  int span = int64_t(track.bottom - track.top - height) * 65536 / 2048;
  return track.bottom - (int64_t(std::clamp(value, -1024, 1024) + 1024) * span >> 16);
}
auto shield_colours(int front, int rear)->std::array<std::array<uint8_t, 3>, 6> {
  std::array<std::array<uint8_t, 3>, 6> out;
  std::array<int, 3> constexpr base{25, 59, 23};
  std::array<int, 3> constexpr bright{59, 59, 23};
  size_t at{0};
  for(int charge : {front, rear}) {
    int v = charge > 1024 ? charge - 1024 : charge;
    int levels[]{v < 384 ? 0 : std::min((v - 384) * 4, 1024), v < 256 ? 0 : std::min((v - 256) * 2, 1024), v};
    for(int level : levels) {
      for(size_t i{0}; i < 3; ++i) {
        out[at][i] =
            uint8_t(charge > 1024 ? base[i] + ((bright[i] - base[i]) * level >> 10) : base[i] * level >> 10);
      }
      ++at;
    }
  }
  return out;
}
auto heading_position(int16_t heading, int width, int left)->heading_slice {
  if(width <= 0) {
    throw std::runtime_error{"empty compass window"};
  }
  int total = int64_t(uint16_t(-int(heading))) * 9 * width >> 16;
  int first = total / width;
  return {first, (first + 1) % 9, left - total % width};
}
cockpit_renderer::cockpit_renderer(resource_store const &r, int s)
    : schemes{read_palette(r.read("dpl/cockpit.dpl"))},
      scheme{s} {
  static std::array constexpr names{"apoca", "colossus", "samson", "maverick", "ogre",
                                    "outlaw", "raptor2", "razor", "tomahawk"};
  if(s < 0 || size_t(s) >= names.size()) {
    throw std::runtime_error{"invalid cockpit scheme"};
  }
  std::string stem = names[s];
  auto read{[&](std::string const &ext){return r.read(ext + "/" + stem + "." + ext);}};
  layout_ = read_cockpit_layout(read("gau"), read("vue"));
  for(int i{0}; i < 3; ++i) {
    canopies[i] = read_bitmaps(read("hb" + std::to_string(i))).at(0);
    if(canopies[i].width != 640 || canopies[i].height != 480) {
      throw std::runtime_error{"unexpected high-resolution canopy size"};
    }
  }
  for(int i{0}; i < 4; ++i) {
    regions_[i] = read_cockpit_regions(read("hd" + std::to_string(i)), 640, 480);
  }
  throttle = read_bitmaps(r.read("hba/throttle.hba"));
  heading = read_bitmaps(r.read("hba/hudhtick.hba"));
  hud = read_bitmaps(r.read("hba/hud.hba"));
}
auto cockpit_renderer::projection(int view) const->camera_projection {
  auto const &v{layout_.views.at(view)};
  return {9, 256, 256, {(v.centre[0] - v.origin[0]) * 2, (v.centre[1] - v.origin[1]) * 2}};
}
auto cockpit_renderer::viewport(int view) const->rectangle {
  auto r = layout_.views.at(view).viewport;
  return {r.left * 2, r.top * 2, r.right * 2, r.bottom * 2};
}
auto cockpit_renderer::draw(framebuffer &frame, palette const &world, cockpit_values const &v, int view) const
->palette {
  if(frame.width() != 640 || frame.height() != 480) {
    throw std::runtime_error{"cockpit requires 640x480 canvas"};
  }
  auto colours = world;
  auto set{[&](int i, std::array<uint8_t, 3> const &c){
    colours.dac_colours[i] = c;
    colours.colours[i] = display_colour(c);
  }};
  for(int i{0}; i < 24; ++i) {
    set(42 + i, schemes.dac_colours[32 + scheme * 24 + i]);
  }
  auto shields = shield_colours(v.front, v.rear);
  for(size_t i{0}; i < shields.size(); ++i) {
    set(66 + i, shields[i]);
  }
  paint(frame, v, view);
  return colours;
}
void cockpit_renderer::backdrop(framebuffer &frame, int view) const {
  frame.clip({0, 0, 639, 479});
  // Startup blits HB1 before HB0. The native bitmap blitter skips colour 0,
  // retaining HB1 under transparent forward pixels in their six-row overlap.
  if(view == 0) {
    frame.image(canopies[1], 0, layout_.views[1].origin[1] * 2, true);
  }
  frame.image(canopies.at(std::min(view, 2)), 0, 0, true, view == 3);
}
void cockpit_renderer::paint(framebuffer &frame, cockpit_values const &v, int view) const {
  frame.clip({0, 0, 639, 479});
  auto const &mask{regions_.at(view).all};
  auto const &art{canopies.at(std::min(view, 2))};
  for(int y{0}; y < 480; ++y) {
    for(int x{0}; x < 640; ++x) {
      auto i = size_t(y) * 640 + x;
      auto colour = art.pixels[size_t(y) * 640 + (view == 3 ? 639 - x : x)];
      if(!mask[i] && colour) {
        frame.pixels()[i] = colour;
      }
    }
  }
  // Startup installs HB1 and then HB0. The forward image owns the overlap.
  if(view == 1) {
    int first = layout_.views[1].origin[1] * 2;
    for(int y{0}; y < 480 - first; ++y) {
      for(int x{0}; x < 640; ++x) {
        if(auto colour = canopies[0].pixels[size_t(first + y) * 640 + x]) {
          frame.pixel(x, y, colour);
        }
      }
    }
  }
  if(view != 0) {
    return;
  }
  draw_energy_meter(frame, layout_.rect(564), v.energy);
  auto track = layout_.rect(1016);
  auto top{[&](int value){
    return throttle_bottom(track, int(throttle.at(1).height), value) - int(throttle[1].height);
  }};
  // ThrottleSlider_PaintV mirrors the lever when its track is right of centre.
  frame.image(throttle[1], track.left, top(v.throttle), false, track.left > 320);
  frame.image(throttle.at(0), track.left + layout_.words[1072 / 4] * 2, top(0));
  if(v.hud_dark) {
    return;
  }
  auto tape = layout_.rect(1104);
  auto slice = heading_position(v.heading, tape.right - tape.left, tape.left);
  frame.clip({tape.left, 0, tape.right, 479});
  frame.image(heading.at(slice.first), slice.x, tape.top, true);
  frame.image(heading.at(slice.second), slice.x + tape.right - tape.left, tape.top, true);
  frame.clip({0, 0, 639, 479});
  // The twist indicator's anchor is derived from the heading tape.
  int bar_x = tape.left + 30;
  int bar_y = tape.top - 20;
  int twist = std::clamp<int>(v.twist, -0x38e3, 0x38e3);
  int left = bar_x + (twist + 0x38e3) * 180 / (0x38e3 * 2) + (twist < 0) - 30;
  frame.image(hud.at(11), bar_x, bar_y - 4, true);
  frame.image(hud.at(std::abs(int(v.twist)) > 299 ? 12 : 13), left, bar_y, true);
}
void cockpit_renderer::target(framebuffer &frame, hud_target_input input, int view, int projection_y) const {
  input.projection = projection(view);
  input.projection.centre[1] += projection_y;
  input.reticle = layout_.point(1136);
  input.area = layout_.rect(1148);
  draw_target_indicator(frame, target_indicator(input, hud), hud, regions_.at(view).all);
}
void cockpit_renderer::scroll(framebuffer &frame, int offset, int view) const {
  if(!offset) {
    return;
  }
  auto source = frame;
  int first = layout_.views[1].origin[1] * 2;
  for(int y{0}; y < frame.height(); ++y) {
    for(int x{0}; x < frame.width(); ++x) {
      int sy = y + offset;
      uint8_t colour{0};
      if(sy >= 0 && sy < 480) {
        colour = source.pixels()[size_t(sy) * 640 + x];
      } else if(view == 0 && sy >= 480 && sy - first < 480) {
        colour = canopies[1].pixels[size_t(sy - first) * 640 + x];
      } else if(view == 1 && sy < 0 && first + sy >= 0) {
        colour = canopies[0].pixels[size_t(first + sy) * 640 + x];
      }
      frame.pixels()[size_t(y) * 640 + x] = colour;
    }
  }
}
cockpit_palette::cockpit_palette(resource_store const &r, int world, int scheme) {
  palettes[0] = read_palette(r.read("dpl/world" + std::to_string(world) + ".dpl"));
  palettes[1] = read_palette(r.read("dpl/impact" + std::to_string(world) + ".dpl"));
  for(int impact{0}; impact < 2; ++impact) {
    auto bank = read_palette(r.read(impact ? "dpl/impactcp.dpl" : "dpl/cockpit.dpl"));
    for(int i{0}; i < 24; ++i) {
      auto rgb = bank.dac_colours.at(32 + scheme * 24 + i);
      palettes[impact].dac_colours[42 + i] = rgb;
      palettes[impact].colours[42 + i] = display_colour(rgb);
    }
  }
  update(false, {}, 512, true);
}
void cockpit_palette::update(bool impact, std::array<int, 2> shields, int balance, bool repaint,
                             bool filling) {
  if(shields != last_shields || balance != last_balance || filling) {
    dirty = 2;
  }
  if(repaint || dirty == 2) {
    auto rings = shield_colours(shields[0], shields[1]);
    for(size_t i{0}; i < rings.size(); ++i) {
      palettes[impact].dac_colours[66 + i] = rings[i];
      palettes[impact].colours[66 + i] = display_colour(rings[i]);
    }
  }
  if(!repaint && dirty) {
    --dirty;
  }
  last_shields = shields;
  last_balance = balance;
}
} // namespace earthsiege2

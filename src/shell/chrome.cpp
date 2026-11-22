#include "chrome.h"
#include <algorithm>
#include "render/line_raster.h"
namespace earthsiege2 {
auto inside(rectangle p, rectangle c)->rectangle {
  return {p.left + c.left, p.top + c.top, p.left + c.right, p.top + c.bottom};
}
clip_scope::clip_scope(framebuffer &frame, rectangle area)
  : target{frame},
    previous{frame.clip()} {
  target.clip({std::max(previous.left, area.left), std::max(previous.top, area.top),
               std::min(previous.right, area.right), std::min(previous.bottom, area.bottom)});
}
clip_scope::~clip_scope() {
  target.clip(previous);
}
shell_painter::shell_painter(framebuffer &frame, font const &font_face)
  : target{frame},
    face{font_face} {}
void shell_painter::corners(rectangle r, uint8_t c) {
  target.pixel(r.left + 1, r.top + 1, c);
  target.pixel(r.right - 1, r.top + 1, c);
  target.pixel(r.right - 1, r.bottom - 1, c);
  target.pixel(r.left + 1, r.bottom - 1, c);
}
void shell_painter::panel(rectangle r, uint8_t c, bool fill) {
  clip_scope const scope{target, r};
  if(fill) {
    target.fill({r.left + 1, r.top + 1, r.right - 1, r.bottom - 1}, 0x10);
  }
  target.fill({r.left + 1, r.top, r.right - 1, r.top}, c);
  target.fill({r.right, r.top + 1, r.right, r.bottom - 1}, c);
  target.fill({r.left + 1, r.bottom, r.right - 1, r.bottom}, c);
  target.fill({r.left, r.top + 1, r.left, r.bottom - 1}, c);
  corners(r, c);
}
void shell_painter::dither(rectangle r, int first_row, uint8_t c) {
  for(int y = r.top + first_row; y < r.bottom; ++y) {
    for(int x = r.left + 1 + ((y - r.top - first_row) & 1); x < r.right; x += 2) {
      target.pixel(x, y, c);
    }
  }
}
void shell_painter::framed(rectangle r, uint8_t border, uint8_t colour, bool fill) {
  clip_scope const scope{target, r};
  panel(r, border, fill);
  dither(r, 1, colour);
  corners(r, border);
}
void shell_painter::titled(rectangle r, uint8_t border, uint8_t colour, uint8_t body, int height, int first,
                           int last, bool fill, bool hatch) {
  clip_scope const scope{target, r};
  panel(r, border, fill);
  target.fill({r.left + 1, r.top + 1, r.right - 1, r.top + height - 1}, colour);
  if(hatch) {
    for(int band{0}; band < 26; ++band) {
      for(int i{0}; i < 14; ++i) {
        int const x = r.left - 5 + band * 28 + i;
        draw_line(target, {x, r.top + height - 1}, {x + height - 2, r.top + 1}, target.clip(), 13);
      }
    }
    target.fill({r.left, r.top + 1, r.left, r.top + height}, border);
    target.fill({r.right, r.top + 1, r.right, r.top + height}, border);
    target.fill({r.left + first, r.top + 1, r.left + last, r.top + height - 1}, colour);
  }
  if(!fill) {
    dither(r, height, body);
  }
  corners(r, border);
  target.fill({r.left, r.top + height, r.right, r.top + height}, border);
}
void shell_painter::remap(rectangle r, uint8_t colour) {
  auto const clip = target.clip();
  auto pixels = target.pixels();
  for(int y = std::max(r.top, clip.top); y <= std::min(r.bottom, clip.bottom); ++y) {
    for(int x = std::max(r.left, clip.left); x <= std::min(r.right, clip.right); ++x) {
      auto &pixel{pixels[size_t(y) * target.width() + x]};
      if(pixel == 0x29) {
        pixel = colour;
      }
    }
  }
}
void shell_painter::string(rectangle r, std::string_view value, text_alignment alignment, uint8_t colour,
                           std::optional<uint8_t> backing, int baseline) {
  clip_scope const scope{target, r};
  if(backing) {
    target.fill({r.left, r.top + 1, r.right - 1, r.bottom - 1}, *backing);
  }
  int x = r.left;
  int const remaining = r.right - r.left - face.text_width(value);
  if(alignment == text_alignment::right) {
    x += remaining;
  }
  if(alignment == text_alignment::centre) {
    x += remaining >> 1;
  }
  target.text(face, value, x, r.top + baseline);
  remap({r.left, r.top + 1, r.right, r.bottom - 1}, colour);
}
void shell_painter::text(rectangle r, std::string_view value, text_alignment alignment, uint8_t colour,
                         std::optional<uint8_t> backing) {
  int const height = r.bottom - r.top;
  string(r, value, alignment, colour, backing, height - (height + 1 - int(face.height)) / 2 - 2);
}
void shell_painter::button(rectangle r, uint8_t border, std::string_view caption, uint8_t colour,
                           bool pressed, std::optional<uint8_t> backing) {
  clip_scope const scope{target, r};
  panel(r, border, true);
  target.fill({r.left + 2, r.top + 1, r.right - 2, r.top + 1}, border);
  target.fill({r.right - 1, r.top + 2, r.right - 1, r.bottom - 2}, border);
  target.fill({r.left + 2, r.bottom - 1, r.right - 2, r.bottom - 1}, border);
  target.fill({r.left + 1, r.top + 2, r.left + 1, r.bottom - 2}, border);
  string({r.left + 1, r.top, r.right, r.bottom}, caption, text_alignment::centre, colour, backing,
         (int(face.height) + r.bottom - r.top + 1) / 2 - 2 + (pressed ? 2 : 0));
}
void shell_painter::divider(rectangle r, uint8_t border, uint8_t colour, int first, bool inner) {
  clip_scope scope{target, r};
  panel(r, border);
  target.fill({r.left + 1, r.top + first, r.right - 1, r.bottom - 1}, colour);
  target.fill({r.left + 1, r.top + first, r.right - 1, r.top + first}, border);
  panel(r, border, false);
  if(inner) {
    target.fill({r.left + 2, r.top + 1, r.right - 1, r.top + 1}, border);
    target.fill({r.right - 1, r.top + 2, r.right - 1, r.bottom - 2}, border);
    target.fill({r.left + 2, r.bottom - 1, r.right - 1, r.bottom - 1}, border);
    target.fill({r.left + 1, r.top + 2, r.left + 1, r.bottom - 2}, border);
  }
}
void shell_painter::edit(rectangle r, std::string_view value, uint8_t colour, bool caret) {
  clip_scope const scope{target, r};
  target.fill(r, 0x10);
  int const baseline = int(face.height) / 2 + (r.bottom - r.top + 1) / 2;
  target.text(face, value, r.left + 1, r.top + baseline);
  if(caret) {
    int const pen = r.left + face.text_width(value);
    target.fill({pen, r.top + baseline - 2, pen + 6, r.top + baseline}, 0x27);
  }
  remap({r.left + 1, r.top + 1, r.right - 1, r.bottom - 1}, colour);
}
} // namespace earthsiege2

#pragma once
#include <optional>
#include "render/framebuffer.h"
namespace earthsiege2 {
enum class text_alignment {
  left,
  right,
  centre
};
auto inside(rectangle parent, rectangle child)->rectangle;
class clip_scope {
  framebuffer &target;
  rectangle previous;

public:
  clip_scope(framebuffer &target, rectangle area);
  ~clip_scope();
};
/// Original shell widget paints, with palette indices and inclusive rectangles.
class shell_painter {
  framebuffer &target;
  font const &face;
  void corners(rectangle r, uint8_t colour);
  void dither(rectangle r, int first_row, uint8_t colour);
  void remap(rectangle r, uint8_t colour);
  void string(rectangle r, std::string_view value, text_alignment alignment, uint8_t colour,
              std::optional<uint8_t> backing, int baseline);

public:
  shell_painter(framebuffer &target, font const &face);
  void panel(rectangle r, uint8_t border, bool fill = true);
  void framed(rectangle r, uint8_t border, uint8_t face, bool fill = true);
  void titled(rectangle r, uint8_t border, uint8_t face, uint8_t body, int header_height, int plate_first,
              int plate_last, bool fill = false, bool hatch = true);
  void button(rectangle r, uint8_t border, std::string_view caption = {}, uint8_t colour = 0x29,
              bool pressed = false, std::optional<uint8_t> backing = {});
  void text(rectangle r, std::string_view value, text_alignment alignment = text_alignment::left,
            uint8_t colour = 0x29, std::optional<uint8_t> backing = {});
  void divider(rectangle r, uint8_t border, uint8_t colour, int first, bool inner = false);
  void edit(rectangle r, std::string_view value, uint8_t colour = 0x29, bool caret = false);
};
} // namespace earthsiege2

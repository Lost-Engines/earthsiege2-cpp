#include "frontend.h"
namespace earthsiege2 {
void shell_frontend::paint_report(shell_painter &ui) {
  rectangle constexpr panel{279, 43, 632, 299};
  std::array<rectangle, 20> constexpr rects{
      {{0x19, 0x2e, 0xba, 0x3c},  {0x19, 0x41, 0xba, 0x4f},  {0x19, 0x53, 0xba, 0x61},
       {0xc6, 0x2e, 0x127, 0x3c}, {0xc6, 0x41, 0x127, 0x4f}, {0xc6, 0x53, 0x127, 0x61},
       {0x19, 0x74, 0x65, 0x82},  {0x66, 0x74, 0xa8, 0x82},  {0xa9, 0x74, 0xe7, 0x82},
       {0xe8, 0x74, 0x127, 0x82}, {0x19, 0x8c, 0x65, 0x9a},  {0x19, 0xa2, 0x65, 0xb0},
       {0x19, 0xc3, 0x65, 0xd1},  {0x66, 0x8c, 0x9a, 0x9a},  {0x66, 0xa2, 0x9a, 0xb0},
       {0x9b, 0x8c, 0xd9, 0x9a},  {0x9b, 0xa2, 0xd9, 0xb0},  {0xda, 0x8c, 0x118, 0x9a},
       {0xda, 0xa2, 0x118, 0xb0}, {0x66, 0xc3, 0x9a, 0xd1}}};
  int constexpr labels[]{0x145, 0x148, 0x14a, -1, -1, -1, 0x14c, 0x150, 0x151, 0x152,
                         0x14e, 0x14f, 0x14d, -1, -1, -1, -1,    -1,    -1,    -1};
  size_t figure{};
  for(size_t i = 0; i < rects.size(); ++i) {
    bool label = labels[i] >= 0;
    auto align = !label && i < 6 ? text_alignment::left : text_alignment::right;
    ui.text(inside(panel, rects[i]), label ? caption(labels[i]) : report_figures[figure++], align,
            label ? 0x1a : 0x29);
  }
}
void shell_frontend::paint_replay(shell_painter &ui) {
  rectangle constexpr panel{206, 199, 434, 325};
  ui.titled(panel, 0x27, 0x25, 0x10, 19, 55, 173, false);
  ui.text({206, 199, 434, 218}, caption(0x134), text_alignment::centre);
  int text = game.state == 3 ? 0x135 : 0x137;
  ui.text(inside(panel, {20, 45, 220, 58}), caption(text), text_alignment::centre);
  ui.text(inside(panel, {20, 60, 220, 73}), caption(text + 1), text_alignment::centre);
  control(ui, inside(panel, {10, 102, 108, 117}), 962, caption(0x13a));
  control(ui, inside(panel, {118, 102, 216, 117}), 963, caption(0x139));
}
void shell_frontend::paint_end_of_game(shell_painter &ui) {
  hits.clear();
  rectangle constexpr panel{0xcf, 0xcb, 0x1b4, 0x12a};
  ui.titled(panel, 0x15, 0x25, 0x10, 20, 0x31, 0xb3, true);
  ui.text({panel.left, panel.top, panel.right, panel.top + 20}, caption(0x12e), text_alignment::centre);
  int reason = game.state == 0 ? 0x130 : game.state == 1 ? 0x131 : game.state == 3 ? 0x12f : 0;
  ui.text(inside(panel, {0xc, 0x1e, 0xd6, 0x2b}), caption(reason), text_alignment::centre);
  ui.text(inside(panel, {0xc, 0x2c, 0xd6, 0x39}), caption(0x132), text_alignment::centre);
  control(ui, inside(panel, {0x41, 0x45, 0xa5, 0x54}), 961, caption(0x133));
}
} // namespace earthsiege2

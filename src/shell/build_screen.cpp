#include "frontend.h"
namespace earthsiege2 {
void shell_frontend::paint_build(framebuffer &frame, shell_painter &ui) {
  using align = text_alignment;
  rectangle constexpr box{241, 43, 636, 354};
  rectangle constexpr lower{241, 358, 636, 473};
  ui.titled(box, 0x27, 0x25, 0x25, 19, 127, 266, false);
  ui.text({241, 43, 636, 62}, caption(0xba), align::centre);
  auto list = inside(box, {22, 75, 154, 209});
  auto stats = inside(box, {96, 227, 171, 287});
  ui.framed(list, 0x27, 0x10, true);
  ui.framed(stats, 0x27, 0x10, true);
  ui.text(inside(box, {22, 40, 154, 52}), caption(0xbc), align::centre, 0x1a);
  ui.text(inside(box, {22, 52, 154, 64}), caption(0xbd), align::centre, 0x1a);
  for(int i{0}; i < 9; ++i) {
    auto r = inside(list, {10, 4 + 14 * i, 110, 17 + 14 * i});
    bool lit = i == build_type;
    ui.panel(r, lit ? 0x29 : 0x10);
    ui.text(inside(r, {2, 0, 98, 13}), caption(0x6e + i), align::centre,
            lit ? 0x29
            : game.availability[i] ? 0x27
                                   : 0x10);
    if(game.availability[i]) {
      hits.push_back({850 + i, r});
    }
  }
  auto const &entry{catalog.chassis.at(build_type)};
  int constexpr labels[]{0xbb, 0xbe, 0xbf, 0xc0};
  std::array<std::string, 4> values{std::to_string(entry[1]) + " " + caption(0xc6),
                                    std::to_string(entry[2]) + " " + caption(0xc7), std::to_string(entry[3]),
                                    std::to_string(entry[4]) + " " + caption(0xc6)};
  for(int i{0}; i < 4; ++i) {
    ui.text(inside(box, {8, 233 + 12 * i, 94, 245 + 12 * i}), caption(labels[i]), align::left, 0x1a);
    ui.text(inside(stats, {5, 6 + 12 * i, 69, 18 + 12 * i}), values[i], align::left, 0x17, 0x10);
  }
  pictures.blueprint(frame, ui, inside(box, {178, 45, 384, 301}), build_type);
  ui.framed(lower, 0x27, 0x10, true);
  ui.text(inside(lower, {125, 9, 270, 21}), caption(0xc1), align::centre, 0x1a);
  auto salvage = inside(lower, {145, 26, 250, 44});
  ui.framed(salvage, 0x27, 0x10, true);
  auto net = game.salvage - economy.queued_total(game);
  ui.text(inside(salvage, {1, 3, 104, 15}), std::to_string(net / 1000) + " " + caption(0xc6), align::centre,
          0x17, 0x10);
  bool build = selected_bay >= 0 && !selected_machine() && uint32_t(net) > uint32_t(entry[4] * 1000);
  for(int i{0}; i < 2; ++i) {
    auto r = inside(lower, {55 + 149 * i, 56, 193 + 149 * i, 100});
    ui.framed(r, 0x27, 0x25, true);
    ui.text(inside(r, {8, 6, 130, 18}), caption(0xc2 + i), align::centre, 0x1a);
    control(ui, inside(r, {15, 23, 120, 38}), 860 + i, caption(0xc4 + i), i ? build : can_scrap());
  }
}
} // namespace earthsiege2

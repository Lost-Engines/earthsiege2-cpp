#include "frontend.h"
namespace earthsiege2 {
void shell_frontend::paint_crew(framebuffer &frame, shell_painter &ui) {
  using align = text_alignment;
  rectangle constexpr box{241, 43, 632, 473};
  ui.titled(box, 0x27, 0x25, 0x10, 19, 126, 264, true);
  ui.text({241, 43, 632, 62}, caption(0xa8), align::centre);
  auto portrait = [&](rectangle r, bitmap const *image, int offset, uint8_t colour){
    clip_scope clip{frame, r};
    if(image) {
      frame.image(*image, r.left + offset, r.top + offset, true);
    }
    ui.panel(r, colour, false);
  };
  auto const &pilots = art("dba/c_pilots.dba");
  for(int i = 0; i < 3; ++i) {
    auto r = inside(box, {188 + 64 * i, 25, 247 + 64 * i, 80});
    auto id = current_squad_member(game, i).roster;
    portrait(r, id >= 0 && size_t(id) < pilots.size() ? &pilots[id] : nullptr, 1,
             i == crew_portrait ? 0x29 : 0x21);
    hits.push_back({710 + i, r, true});
  }
  control(ui, inside(box, {153, 392, 223, 407}), 713, caption(0xa9));
  ui.text(inside(box, {10, 29, 180, 41}), caption(0xab), align::right);
  for(int row = 0; row < 4; ++row) {
    auto r = inside(box, {13, 88 + 74 * row, 376, 158 + 74 * row});
    uint8_t border = row == crew_row ? 0x29 : 0x21, body = row < game.positions ? 0x25 : 0x10,
            label = row < game.positions ? 0x19 : 0x1a;
    ui.divider(r, border, body, 0, true);
    auto p = pilot_at_position(game, row);
    auto const *image = row == 0                                                   ? &art("dba/star.dba")[0]
                        : p && p->roster >= 0 && size_t(p->roster) < pilots.size() ? &pilots[p->roster]
                                                                                   : nullptr;
    portrait(inside(r, {11, 9, 67, 61}), image, 0, border);
    std::array<std::string, 3> values{};
    if(p) {
      values[0] = p->name;
      values[1] = caption(0x35 + p->skill);
      values[2] = caption(p->bay >= 0 && game.hangar[p->bay] ? 0x6e + game.hangar[p->bay]->type : 0x7e);
    }
    for(int i = 0; i < 3; ++i) {
      ui.text(inside(r, {100, 11 + 13 * i, 236, 24 + 13 * i}), caption(0xac + i), align::right, label);
      ui.text(inside(r, {239, 11 + 13 * i, 356, 24 + 13 * i}), values[i], align::left, 0x29, body);
    }
    hits.push_back({700 + row, r, true});
  }
}
} // namespace earthsiege2

#include "frontend.h"
namespace earthsiege2 {
void shell_frontend::paint_saves(shell_painter &ui, uint32_t ticks) {
  using align = text_alignment;
  rectangle p{142, 127, 498, 468}, list = inside(p, {9, 28, 347, 198}),
                                   detail = inside(p, {116, 204, 347, 336});
  heading(ui, p, 0x1b, 112, 243, 0x27);
  ui.framed(list, 0x15, 0x10);
  ui.framed(detail, 0x15, 0x10);
  for(int i{0}; i < 10; ++i) {
    auto r = inside(list, {i == 0 || i == 9 ? 10 : 8, 19 + i * 12, 337, 31 + i * 12});
    bool selected = selected_slot == i;
    ui.edit(r, selected && renaming ? save_name : slot_labels[i], selected ? 0x29 : 0x27,
            selected && renaming && save_focus && ((ticks / 500) & 1));
    hits.push_back({500 + i, r, true});
  }
  control(ui, inside(list, {67, 147, 165, 162}), 510, caption(0x33), renaming);
  control(ui, inside(list, {176, 147, 274, 162}), 511, caption(0x34), renaming);
  control(ui, inside(p, {9, 229, 107, 244}), 512, caption(0x1d),
          !renaming && selected_slot >= 0 && mission.has_value());
  control(ui, inside(p, {9, 251, 107, 266}), 513, caption(0x1e),
          !renaming && selected_slot >= 0 && slot_games[selected_slot].has_value());
  control(ui, inside(p, {9, 273, 107, 288}), 514, caption(0x1f), !renaming);
  saved_game const *s =
      selected_slot >= 0 && slot_games[selected_slot] ? &*slot_games[selected_slot] : nullptr;
  auto label{[&](rectangle r, int id, align alignment = align::right){
    ui.text(inside(detail, r), caption(id), alignment, 0x1a);
  }};
  auto value{[&](rectangle r, std::string const &v, align alignment = align::left){
    ui.text(inside(detail, r), v, alignment, 0x29);
  }};
  label({14, 6, 54, 18}, 0x24);
  value({59, 6, 216, 18}, s ? s->player.name : "");
  label({14, 18, 54, 30}, 0x25);
  value({59, 18, 113, 30}, s ? caption(0x35 + s->player.skill) : "");
  label({118, 18, 154, 30}, 0x26);
  value({159, 18, 229, 30}, s ? caption(0x39 + s->player.rank) : "");
  label({90, 36, 142, 48}, 0x2a, align::centre);
  label({145, 36, 197, 48}, 0x2b, align::centre);
  for(int i{0}; i < 3; ++i) {
    int y = 48 + i * 12;
    label({14, y, 84, y + 12}, 0x27 + i);
    std::string current;
    std::string total;
    if(s) {
      int now[]{s->player.herc_kills, s->player.flyer_kills, s->player.base_kills};
      int all[]{s->player.career_herc_kills, s->player.career_flyer_kills, s->player.career_base_kills};
      current = std::to_string(now[i]);
      total = std::to_string(all[i]);
    }
    value({90, y, 142, y + 12}, current, align::centre);
    value({145, y, 197, y + 12}, total, align::centre);
  }
  label({14, 90, 84, 102}, 0x2c);
  value({90, 90, 197, 102}, s ? std::to_string(s->salvage / 1000) + " " + caption(0x2f) : "", align::centre);
  label({14, 102, 84, 114}, 0x2e);
  value({90, 102, 197, 114}, s ? caption(0x76 + s->career.stage) : "", align::centre);
  label({14, 114, 84, 126}, 0x2d);
  value({90, 114, 197, 126}, s ? std::to_string(s->career.mission + 1) : "", align::centre);
}
} // namespace earthsiege2

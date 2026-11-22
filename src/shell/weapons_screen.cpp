#include "frontend.h"
namespace earthsiege2 {
void shell_frontend::paint_weapons(framebuffer &frame, shell_painter &ui) {
  using align = text_alignment;
  rectangle constexpr box{241, 43, 632, 473};
  ui.titled(box, 0x27, 0x25, 0x10, 19, 102, 278, true);
  ui.text({241, 43, 632, 62}, caption(0x9f), align::centre);
  auto inventory = inside(box, {6, 197, 387, 400});
  ui.titled(inventory, 0x27, 0x25, 0x10, 19, 0, 0, true, false);
  ui.text({inventory.left, inventory.top, inventory.right, inventory.top + 19}, caption(0xa0), align::centre);
  auto picture = inside(box, {6, 26, 387, 192});
  ui.divider(picture, 0x15, 0x25, 118);
  auto h = selected_machine();
  int weapon = weapon_id();
  pictures.weapon(frame, picture, weapon, guidance_picture);
  int description = guidance_picture < 0 ? weapon * 3 : 99 + guidance_picture * 3;
  int constexpr tops[]{122, 136, 148};
  int constexpr bottoms[]{136, 148, 160};
  for(int i{0}; i < 3; ++i) {
    ui.text(inside(picture, {1, tops[i], picture.right - picture.left, bottoms[i]}),
            weapon_descriptions.at(description + i), align::centre, 0x29, 0x25);
  }
  if(weapon >= 13 && weapon <= 16) {
    int constexpr kinds[]{2, 1, 0, 3};
    for(int i{0}; i < 4; ++i) {
      control(ui, inside(picture, {338, 5 + 23 * i, 377, 22 + 23 * i}), 632 + i, caption(0xa1 + i), true,
              guidance_kind == kinds[i] ? 0x20 : 0x22);
    }
    control(ui, inside(picture, {257, 97, 377, 114}), 636, caption(0x7e + weapon));
  }
  auto row{[&](int i){
    int id = i == 26 ? 0 : pictures.weapons.at(i).id;
    int local = i < 13 ? i : i - 13;
    int x = i < 13 ? 9 : 191;
    auto r = inside(inventory, {x, 20 + 13 * local, x + 166, 32 + 13 * local});
    bool unlocked = !id || game.inventory[id].unlocked;
    bool live = !h || hardpoint < 0 || pictures.arming[h->type].socket(id, hardpoint + 2);
    uint8_t colour = i == weapon_row ? 0x29 : !unlocked ? 0x10 : live ? 0x27 : 0x25;
    ui.panel(r, i == weapon_row ? 0x29 : 0x10);
    ui.text(inside(r, {2, 0, 139, 12}), caption(0x7e + id), align::left, colour);
    ui.text(inside(r, {141, 0, 165, 12}), id ? std::to_string(game.inventory[id].units.size()) : "  ",
            align::right, colour);
    if((unlocked && live) || i == weapon_row) {
      hits.push_back({650 + i, r});
    }
  }};
  for(int i{0}; i < 27; ++i) {
    if(i != weapon_row) {
      row(i);
    }
  }
  row(weapon_row);
  ui.text(inside(box, {14, 405, 118, 417}), caption(0xa5), align::right);
  control(ui, inside(box, {125, 404, 139, 419}), 630, "<", h != nullptr);
  control(ui, inside(box, {145, 404, 159, 419}), 631, ">", h != nullptr);
}
} // namespace earthsiege2

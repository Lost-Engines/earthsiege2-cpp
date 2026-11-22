#include <algorithm>
#include "frontend.h"
namespace earthsiege2 {
void shell_frontend::paint_armory(framebuffer &frame, shell_painter &ui) {
  using align = text_alignment;
  rectangle constexpr box{0, 45, 639, 473};
  ui.titled(box, 0x27, 0x25, 0x10, 19, 241, 396, true);
  ui.text({0, 45, 639, 64}, caption(0xcf), align::centre);
  auto list = inside(box, {13, 26, 279, 419}), picture = inside(box, {289, 26, 626, 243}),
       details = inside(box, {289, 248, 626, 334}), buttons = inside(box, {289, 339, 626, 396});
  ui.titled(list, 0x27, 0x24, 0x10, 19, 0, 0, true, false);
  ui.text({list.left, list.top, list.right, list.top + 19}, caption(0xd0), align::centre);
  std::array<rectangle, 6> labels{{{10, 25, 75, 37},
                                   {10, 37, 75, 49},
                                   {76, 37, 170, 49},
                                   {180, 37, 220, 49},
                                   {220, 25, 257, 37},
                                   {220, 37, 257, 49}}};
  for(int i{0}; i < 6; ++i) {
    ui.text(inside(list, labels[i]), caption(0xd7 + i), i < 4 ? align::left : align::right);
  }
  for(int i{0}; i < 26; ++i) {
    int id = pictures.weapons.at(i).id;
    auto r = inside(list, {8, 60 + 12 * i, 248, 72 + 12 * i});
    frame.fill(inside(r, {1, 1, 239, 11}), 0x10);
    int queued = std::count_if(game.build_queue.begin(), game.build_queue.end(),
                               [&](auto const &q){return q[1] == id;});
    std::array<std::string, 4> text{queued ? "[ " + std::to_string(queued) + " ]" : "[   ]",
                                    weapon_names.at(id), std::to_string(game.inventory[id].units.size()),
                                    std::to_string(economy.weapon_price(id) / 1000)};
    int constexpr cuts[]{2, 50, 180, 201, 238};
    uint8_t colour = !game.inventory[id].unlocked ? 0x10 : i == armory_row ? 0x29 : 0x27;
    for(int j{0}; j < 4; ++j) {
      ui.text(inside(r, {cuts[j], 0, cuts[j + 1], 12}), text[j], j < 2 ? align::left : align::right, colour);
    }
    if(game.inventory[id].unlocked) {
      hits.push_back({900 + i, r});
    }
  }
  ui.divider(picture, 0x15, 15, 119);
  pictures.weapon(frame, picture, pictures.weapons[armory_row].id);
  int constexpr tops[]{138, 150, 162, 174, 188};
  int constexpr bottoms[]{150, 162, 174, 188, 200};
  for(int i{0}; i < 5; ++i) {
    ui.text(inside(picture, {0, tops[i], picture.right - picture.left, bottoms[i]}),
            weapon_information.at(armory_row * 5 + i), align::centre, 0x29, 15);
  }
  ui.framed(details, 0x15, 15, true);
  for(int i{0}; i < 2; ++i) {
    ui.text(inside(details, {74, 9 + 12 * i, 220, 21 + 12 * i}), caption(0xd3 + i), align::left);
    ui.text(inside(details, {220, 9 + 12 * i, 235, 21 + 12 * i}),
            std::to_string(i ? 5 - game.free_build_slots : game.free_build_slots), align::centre, 0x29, 0x10);
  }
  ui.text(inside(details, {40, 43, 162, 55}), caption(0xd5), align::left);
  ui.text(inside(details, {162, 43, 254, 55}), caption(0xd6), align::right);
  auto queued = economy.queued_total(game);
  for(int i{0}; i < 2; ++i) {
    auto r = inside(details, {49 + 126 * i, 61, 147 + 126 * i, 78});
    ui.button(r, 0x13);
    ui.text({r.left + 1, r.top, r.right, r.bottom},
            std::to_string(i ? queued : game.salvage - queued) + " " + caption(0xc8), align::centre, 0x29,
            0x10);
  }
  ui.framed(buttons, 0x15, 15, true);
  control(ui, inside(buttons, {49, 20, 147, 35}), 930, caption(0xd1), preferences[45] != 0);
  control(ui, inside(buttons, {175, 20, 273, 35}), 931, caption(0xd2));
}
} // namespace earthsiege2

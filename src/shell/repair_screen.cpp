#include "frontend.h"
namespace earthsiege2 {
void shell_frontend::paint_repair(framebuffer &, shell_painter &ui) {
  using align = text_alignment;
  rectangle constexpr box{241, 43, 632, 473};
  ui.titled(box, 0x27, 0x25, 0x10, 19, 127, 266, true);
  ui.text({241, 43, 632, 62}, caption(0x3d), align::centre);
  auto external = inside(box, {4, 26, 229, 261});
  auto internal = inside(box, {4, 267, 229, 419});
  for(auto [r, id] : {std::pair{external, 0x3e}, std::pair{internal, 0x3f}}) {
    ui.titled(r, 0x27, 0x25, 0x10, 19, 0, 0, true, false);
    ui.text({r.left, r.top, r.right, r.top + 19}, caption(id), align::centre);
  }
  hits.push_back({829, internal, true});
  int constexpr names[2][15] = {
      {0x4e, 0x4f, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x5b, 0x5c},
      {0x4e, 0x5d, 0x5e, 0x5f, 0x60, 0x61, 0x62, 0x63, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x5b, 0x5c}};
  auto h = selected_machine();
  auto row{[&](int category, int index){
    auto panel = category == 1 ? internal : external;
    int y = (category == 2 ? 114 : 28) + 12 * index;
    auto r = inside(panel, {12, y, 213, y + 12});
    bool selected = repair_category == category && repair_index == index;
    ui.panel(r, selected ? 0x29 : 0x10);
    int condition = h ? economy.item_condition(*h, category, index) : 100;
    std::string name = caption(names[repair_flyer_names][(category == 1 ? 6 : 0) + index * (category != 2)]),
                number, pct = std::to_string(condition) + "%";
    bool live{true};
    if(category == 2) {
      if(!h || size_t(index) >= h->mounts.size()) {
        name = number = pct = " ";
        live = false;
      } else {
        auto const &unit{h->mounts[index]};
        name = caption(unit ? 0x7e + unit->weapon : 0x7d);
        number = std::to_string(index + 1);
        if(!unit) {
          pct = " ";
          live = false;
        }
      }
    }
    ui.text(inside(r, {2, 0, 148, 12}), name, align::left, selected ? 0x29 : 0x27);
    ui.text(inside(r, {148, 0, 171, 12}), number, align::left, selected ? 0x29 : 0x27);
    ui.text(inside(r, {171, 0, 199, 12}), pct, align::right, condition_colour(condition));
    if(live) {
      hits.push_back({category == 1 ? 820 + index : 800 + (category == 2 ? 6 : 0) + index, r, true});
    }
  }};
  for(int c : {0, 2, 1}) {
    for(int i{0}; i < (c == 0 ? 6 : c == 1 ? 9 : 10); ++i) {
      if(c != repair_category || i != repair_index) {
        row(c, i);
      }
    }
  }
  row(repair_category, repair_index);
  ui.text(inside(box, {239, 26, 377, 38}), caption(0x40), align::centre);
  readout(ui, inside(box, {255, 43, 360, 62}), caption(repair_mode_caption));
  ui.text(inside(box, {239, 72, 377, 84}), caption(0x43), align::centre);
  auto net = game.salvage - economy.queued_total(game);
  readout(ui, inside(box, {255, 89, 360, 107}), std::to_string(net) + " " + caption(0xc8));
  auto item = inside(box, {239, 119, 377, 244}), total = inside(box, {239, 251, 377, 335}),
       scrap = inside(box, {239, 342, 377, 385});
  for(auto [r, id] : {std::pair{item, 0x4b}, std::pair{total, 0x48}, std::pair{scrap, 0x47}}) {
    ui.framed(r, 0x15, 0x25);
    ui.text(inside(r, {8, 6, 130, 18}), caption(id), align::centre, 0x1a);
  }
  auto item_cost = h ? economy.item_repair_cost(*h, repair_category, repair_index) : 0;
  auto all_cost = h ? economy.repair_cost(*h, 100) : 0;
  for(auto [r, cost] : {std::pair{item, item_cost}, std::pair{total, all_cost}}) {
    ui.text(inside(r, {8, 24, 130, 36}), caption(0x49), align::centre, 0x1a);
    readout(ui, inside(r, {15, 36, 120, 54}), std::to_string(cost) + " " + caption(0xc8));
  }
  ui.text(inside(item, {8, 62, 130, 74}), caption(0x4c), align::centre, 0x1a);
  readout(
      ui, inside(item, {15, 75, 120, 93}),
      caption(0x68 + condition_level(h ? economy.item_condition(*h, repair_category, repair_index) : 100)));
  control(ui, inside(item, {15, 104, 120, 119}), 830, caption(0x4d),
          h && uint32_t(net) >= uint32_t(item_cost));
  control(ui, inside(total, {15, 63, 120, 78}), 831, caption(0x4a), h && uint32_t(net) >= uint32_t(all_cost));
  control(ui, inside(scrap, {15, 23, 120, 38}), 832, caption(0x46), can_scrap());
  control(ui, inside(box, {274, 403, 342, 418}), 833, caption(0x44));
}
} // namespace earthsiege2

#include <algorithm>
#include <format>
#include "frontend.h"
#include "simulation/fixed_math.h"
namespace earthsiege2 {
using align = text_alignment;
auto shell_frontend::selected_machine()->hangar_machine * {
  return selected_bay >= 0 && selected_bay < 8 && game.hangar[selected_bay] ? &*game.hangar[selected_bay]
                                                                            : nullptr;
}
auto shell_frontend::weapon_id() const->int {
  return size_t(weapon_row) < pictures.weapons.size() ? pictures.weapons[weapon_row].id : 0;
}
void shell_frontend::snapshot_repairs() {
  repair_snapshot_salvage = game.salvage;
  if(auto h = selected_machine()) {
    repair_snapshot = h->condition;
  }
}
void shell_frontend::select_bay(int bay, bool assign) {
  if(bay == selected_bay || bay < -1 || bay >= 8) {
    return;
  }
  auto *h = bay >= 0 && game.hangar[bay] ? &*game.hangar[bay] : nullptr;
  if(page != shell_page::build && bay >= 0 && (!h || h->progress != 100)) {
    return;
  }
  if(page == shell_page::crew && h && h->type == 8 && crew_row != 0) {
    return;
  }
  selected_bay = bay;
  if(page == shell_page::crew && assign) {
    assign_pilot_bay(game, crew_row, bay);
  }
  if(page == shell_page::weapons) {
    hardpoint = -1;
    weapon_row = 0;
    guidance_picture = -1;
  }
  if(page == shell_page::repair) {
    repair_category = repair_index = 0;
    repair_internals = false;
    repair_flyer_names = h && h->type == 8;
    snapshot_repairs();
  }
}
void shell_frontend::visit_tab(int tab) {
  std::array constexpr pages{shell_page::main,  shell_page::saves,  shell_page::weapons, shell_page::repair,
                             shell_page::build, shell_page::armory, shell_page::crew,    shell_page::mission};
  auto next = pages.at(tab);
  if(page == next && !(tab == 7 && mission_inactive)) {
    return;
  }
  if(!campaign_mode && tab >= 3 && tab <= 5) {
    return;
  }
  sounds.push_back(true);
  if(tab == 6) {
    change_page(next);
    for(int row : {0, 1, 2, 3, 0}) {
      auto p = pilot_at_position(game, row);
      select_bay(p ? p->bay : -1);
      crew_row = row;
    }
    for(int i = 0; i < 8; ++i) {
      if(game.hangar[i]) {
        select_bay(i);
    }
      }
  } else {
    if(tab == 2 || tab == 3) {
      auto h = selected_machine();
      if(!h || h->progress != 100) {
        for(int i = 0; i < 8; ++i) {
          if(game.hangar[i] && game.hangar[i]->progress == 100) {
            select_bay(i);
            break;
          }
      }
        }
    }
    change_page(next);
    if(tab == 2) {
      hardpoint = -1;
      weapon_row = 0;
      guidance_picture = -1;
    }
    if(tab == 3) {
      repair_category = repair_index = 0;
      repair_internals = false;
      if(preferences[44] < 2) {
        repair_mode_caption = preferences[44] ? 0x41 : 0x42;
      }
      snapshot_repairs();
    }
    if(tab == 4) {
      build_type = 0;
    }
    if(tab == 5) {
      armory_row = 0;
    }
    if(tab == 7) {
      campaign_map = false;
      mission_inactive = false;
      queue_briefing();
      mission_text_view = 1;
      mission_text_page = 0;
    }
  }
}
auto shell_frontend::can_scrap() const->bool {
  int count{};
  for(auto const &h : game.hangar) {
    if(h && deployable(*h)) {
      ++count;
  }
    }
  return selected_bay >= 0 && game.hangar[selected_bay] && count != 1 &&
         game.availability.at(game.hangar[selected_bay]->type);
}
void shell_frontend::select_hardpoint(int slot) {
  auto h = selected_machine();
  if(!h || slot < 0 || size_t(slot) >= h->mounts.size() || slot == hardpoint) {
    return;
  }
  hardpoint = slot;
  int id = h->mounts[slot] ? h->mounts[slot]->weapon : 0;
  weapon_row = int(pictures.weapons.size());
  for(size_t i = 0; i < pictures.weapons.size(); ++i) {
    if(pictures.weapons[i].id == id) {
      weapon_row = i;
  }
    }
  guidance_picture = -1;
  guidance_kind = h->mounts[slot] ? h->mounts[slot]->ammunition : 5;
}
void shell_frontend::paint_squad(framebuffer &frame, shell_painter &ui) {
  auto h = selected_machine();
  if(page == shell_page::repair) {
    auto hot = pictures.diagram(frame, ui, h, repair_internals);
    for(auto const &[id, r] : hot) {
      hits.push_back({800 + id, r, true});
    }
  } else {
    pictures.bay(frame, ui, h, page == shell_page::weapons ? hardpoint : -1);
    if(h && page == shell_page::weapons) {
      for(size_t i = 0; i < std::min(h->mounts.size(), pictures.arm_hotspots[h->type].size()); ++i) {
        hits.push_back({620 + int(i), inside({5, 43, 235, 303}, pictures.arm_hotspots[h->type][i]), true});
    }
      }
  }
  ui.text({5, 308, 37, 321}, caption(0x65), align::left, 0x1a);
  ui.text({5, 321, 37, 334}, caption(0x66), align::left, 0x1a);
  ui.text({141, 308, 234, 321}, caption(0x67), align::right, 0x1a);
  auto pilot = pilot_in_bay(game, selected_bay);
  ui.text({40, 308, 130, 321}, h ? (pilot ? pilot->name : caption(0x6d)) : "", align::left, 0x17, 0x10);
  ui.text({40, 321, 130, 334}, h && pilot ? caption(0x35 + pilot->skill) : "", align::left, 0x17, 0x10);
  if(h) {
    auto condition = overall_condition(*h);
    ui.text({141, 321, 234, 334},
            h->progress != 100 ? std::to_string(h->progress) + caption(0x6c)
                               : caption(0x68 + condition_level(condition)),
            align::right, h->progress != 100 ? 0x20 : condition_colour(condition), 0x10);
  }
  rectangle roster{6, 340, 236, 474};
  ui.titled(roster, 0x27, 0x25, 0x10, 19, 0, 0, false, false);
  ui.text({6, 340, 236, 359}, caption(0x64), align::centre);
  for(int i = 0; i < 8; ++i) {
    auto r = inside(roster, {9, 22 + 14 * i, 226, 35 + 14 * i});
    ui.panel(r, i == selected_bay ? 0x29 : 0x10);
    auto p = pilot_in_bay(game, i);
    auto const &machine = game.hangar[i];
    std::array<std::string, 4> texts{
        std::to_string(i + 1) + ".", machine ? caption(0x6e + machine->type) : "", "-",
        machine ? (machine->progress != 100 ? std::to_string(machine->progress) + caption(0x6c)
                   : p                      ? p->name
                                            : "")
                : ""};
    int constexpr cuts[]{2, 33, 112, 123, 216};
    align constexpr aligns[]{align::centre, align::left, align::centre, align::left};
    auto colour = machine ? condition_colour(overall_condition(*machine)) : 0x27;
    for(int j = 0; j < 4; ++j) {
      ui.text(inside(r, {cuts[j], 0, cuts[j + 1], r.bottom - r.top}), texts[j], aligns[j],
              j == 1 ? colour : 0x27);
    }
    hits.push_back({600 + i, r, true});
  }
}
void shell_frontend::paint_scrap(shell_painter &ui) {
  hits.clear();
  rectangle r{203, 199, 431, 329};
  ui.titled(r, 0x27, 0x25, 0x10, 20, 63, 166);
  ui.text({203, 199, 431, 219}, caption(0xc9), align::centre);
  ui.framed(inside(r, {5, 24, 223, 96}), 0x15, 0x25, true);
  ui.framed(inside(r, {10, 32, 216, 88}), 0x15, 0x25, true);
  auto h = selected_machine();
  int weapon = pictures.weapons.at(armory_row).id;
  auto value =
      scrap_dialog == 1 ? (h ? economy.scrap_value(*h) : 0) : economy.stock_scrap_value(game, weapon);
  ui.text(inside(r, {12, 46, 214, 59}), caption(scrap_dialog == 1 ? 0xcc : 0xce), align::centre);
  ui.text(inside(r, {12, 60, 214, 73}), std::to_string(value / 1000) + " " + caption(0xcd), align::centre);
  control(ui, inside(r, {10, 106, 108, 121}), 950, caption(0xca));
  control(ui, inside(r, {118, 106, 216, 121}), 951, caption(0xcb));
}
void shell_frontend::fire_hangar(int id, bool right) {
  auto h = selected_machine();
  if(id >= 600 && id < 608) {
    select_bay(id - 600, true);
    return;
  }
  if(id >= 620 && id < 630) {
    select_hardpoint(id - 620);
    return;
  }
  if(id == 630 || id == 631) {
    if(h && !h->mounts.empty()) {
      select_hardpoint(id == 631        ? (hardpoint + 1) % h->mounts.size()
                       : hardpoint <= 0 ? int(h->mounts.size()) - 1
                                        : hardpoint - 1);
    }
    return;
  }
  if(id >= 632 && id < 636) {
    int constexpr kind[]{2, 1, 0, 3};
    guidance_picture = guidance_kind = kind[id - 632];
    if(h && hardpoint >= 0 && h->mounts[hardpoint]) {
      h->mounts[hardpoint]->ammunition = guidance_kind;
    }
    return;
  }
  if(id == 636) {
    guidance_picture = -1;
    return;
  }
  if(id >= 650 && id < 677) {
    int row = id - 650, weapon = row == 26 ? 0 : pictures.weapons.at(row).id;
    if(h && hardpoint >= 0) {
      auto const &unit = h->mounts[hardpoint];
      if(weapon && game.inventory[weapon].units.empty() &&
         (!unit || (unit->ammunition != weapon && unit->weapon != weapon))) {
        return;
      }
      economy.fit_weapon(game, selected_bay, hardpoint, weapon);
      guidance_kind = h->mounts[hardpoint] ? h->mounts[hardpoint]->ammunition : 5;
    }
    weapon_row = row;
    guidance_picture = -1;
    return;
  }
  if(id >= 700 && id < 704) {
    int row = id - 700;
    auto p = pilot_at_position(game, row);
    select_bay(p ? p->bay : -1);
    crew_row = row;
    return;
  }
  if(id >= 710 && id < 713) {
    crew_portrait = id - 710;
    assign_squad_member(game, crew_row, crew_portrait, selected_bay);
    return;
  }
  if(id == 713) {
    if(crew_row && pilot_at_position(game, crew_row)) {
      clear_crew_position(game, crew_row);
      select_bay(-1, true);
    }
    return;
  }
  if(id >= 800 && id < 816) {
    int row = id - 800;
    if(row >= 6 && (!h || size_t(row - 6) >= h->mounts.size() || !h->mounts[row - 6])) {
      return;
    }
    repair_internals = false;
    repair_category = row < 6 ? 0 : 2;
    repair_index = row < 6 ? row : row - 6;
    return;
  }
  if(id >= 820 && id < 829) {
    repair_internals = true;
    repair_category = 1;
    repair_index = id - 820;
    return;
  }
  if(id == 829) {
    repair_internals = true;
  }
  if(id == 830 && h) {
    game.salvage = wrap_long(int64_t(game.salvage) - economy.repair_item(*h, repair_category, repair_index));
  }
  if(id == 831 && h) {
    game.salvage = wrap_long(int64_t(game.salvage) - economy.repair_all(*h));
  }
  if(id == 832 || id == 860) {
    scrap_dialog = 1;
  }
  if(id == 833) {
    game.salvage = repair_snapshot_salvage;
    if(h) {
      h->condition = repair_snapshot;
    }
  }
  if(id >= 850 && id < 859) {
    build_type = id - 850;
  }
  if(id == 861 && selected_bay >= 0 && !h) {
    game.salvage = wrap_long(int64_t(game.salvage) - economy.order_chassis(game, selected_bay, build_type));
  }
  if(id >= 900 && id < 926) {
    int row = id - 900, weapon = pictures.weapons[row].id;
    if(armory_row == row && preferences[45]) {
      if(right) {
        int count = std::count_if(game.build_queue.begin(), game.build_queue.end(),
                                  [&](auto const &q){ return q[1] == weapon; });
        economy.dequeue(game, weapon);
        for(int i = 1; i < count; ++i) {
          economy.enqueue(game, weapon);
        }
      } else {
        economy.enqueue(game, weapon);
      }
    } else {
      armory_row = row;
    }
  }
  if(id == 930) {
    int weapon = pictures.weapons[armory_row].id;
    for(int i = 0; i < 5; ++i) {
      economy.dequeue(game, weapon);
    }
  }
  if(id == 931) {
    scrap_dialog = 2;
  }
  if(id == 950) {
    scrap_dialog = 0;
  }
  if(id == 951) {
    int kind = scrap_dialog;
    scrap_dialog = 0;
    if(kind == 1 && h) {
      game.salvage = wrap_long(int64_t(game.salvage) + economy.scrap_hangar(game, selected_bay));
      clear_bay_assignment(game, selected_bay);
      if(page == shell_page::repair) {
        for(int i = 0; i < 8; ++i) {
          if(game.hangar[i] && game.hangar[i]->progress == 100) {
            select_bay(i);
            break;
          }
      }
        }
    } else if(kind == 2) {
      game.salvage =
          wrap_long(int64_t(game.salvage) + economy.scrap_stock(game, pictures.weapons[armory_row].id));
      economy.refresh_queue(game, preferences[45]);
    }
  }
}
} // namespace earthsiege2

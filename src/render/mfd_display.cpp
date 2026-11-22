#include "mfd_display.h"
#include <algorithm>
#include "render/ui_primitives.h"
namespace earthsiege2 {
namespace {
auto upper(std::string s)->std::string {
  for(auto &c : s) {
    if(c >= 'a' && c <= 'z') {
      c = char(c - 'a' + 'A');
    }
  }
  return s;
}
auto shifted(rectangle r, vec2<int> o)->rectangle {
  return {r.left + o[0], r.top + o[1], r.right + o[0], r.bottom + o[1]};
}
} // anonymous namespace
mfd_display::mfd_display(resource_store const &r, mission_script const &script, mission_scene const &scene,
                         std::span<squad_member const> squad, size_t self)
    : resources{r},
      structures{read_structure_types(r.read("dat/bases.dat"))},
      identities(scene.actors.size()),
      fonts{read_font(r.read("hfn/white.hfn")), read_font(r.read("hfn/red.hfn")),
            read_font(r.read("hfn/cpgreen.hfn")), read_font(r.read("hfn/cpblue.hfn"))},
      strings{read_string_groups(r.read("str/strings0.str"))},
      player{self} {
  comm_plates = read_bitmaps(r.read("hba/mfd.hba"));
  comm_yellow = read_font(r.read("hfn/cpylw.hfn"));
  missile_red = read_font(r.read("hfn/cpred.hfn"));
  comm_off = read_font(r.read("hfn/cpoff.hfn"));
  map_bounds = mission_map_bounds(script);
  terrain_map = build_navigation_map(scene.ground, map_bounds);
  binary_reader colours{r.read("dat/colors.dat")};
  for(auto &v : logical) {
    v = uint8_t(colours.integer<int16_t>());
  }
  for(auto [bank, stem] : {std::pair{1, "bases"}, {2, "vehicles"}, {3, "flyers"}}) {
    silhouettes[bank] = read_bitmaps(r.read("hba/" + std::string(stem) + ".hba"));
  }
  std::vector<std::string> names;
  for(auto const &group : read_string_groups(r.read("str/pilots.str"))) {
    for(auto const &s : group) {
      names.push_back(s.text);
    }
  }
  roster.push_back(self);
  for(auto id : scene.groups.at(scene.actors.at(self).group).actors) {
    if(id != self) {
      roster.push_back(id);
    }
  }
  for(size_t i{0}; i < identities.size(); ++i) {
    auto const &actor{scene.actors[i]};
    auto &ident{identities[i]};
    ident.stem = actor.model.substr(4, actor.model.size() - 8);
    ident.squadmate = i != self && std::ranges::find(roster, i) != roster.end();
    if(ident.squadmate && actor.roster >= 0 && size_t(actor.roster) < squad.size()) {
      ident.pilot = names.at(squad[actor.roster].pilot);
    }
    if(actor.kind == actor_kind::herc) {
      ident.name = upper(read_chassis_profile(r.read("dat/" + ident.stem + ".dat")).name);
    }
    if(actor.kind == actor_kind::flyer) {
      binary_reader type{r.read("dat/" + ident.stem + ".dat")};
      type.seek(18);
      ident.name = upper(type.cstring());
    }
  }
}
auto mfd_display::diagram(std::string const &stem)->diagram_asset const& {
  auto it = diagrams.find(stem);
  if(it == diagrams.end()) {
    it = diagrams
             .emplace(stem, diagram_asset{read_paper_doll(resources.read("pdg/" + stem + ".pdg")),
                                          read_bitmaps(resources.read("hba/" + stem + ".hba"))})
             .first;
  }
  return it->second;
}
auto mfd_display::read_subject(int id, mission_scene const &scene, mission_combat const &combat) const
->status_subject {
  status_subject s;
  if(id < 0) {
    return s;
  }
  s.present = true;
  s.target_component = target_component;
  s.own = size_t(id) == player;
  auto const &actor{scene.actors.at(id)};
  auto const &u{combat.unit(id)};
  auto const &ident{identities.at(id)};
  s.position = actor.position;
  s.side = u.side;
  s.destroyed = u.destroyed;
  s.immobile = u.immobile;
  s.damage = combat.overall_damage(id);
  s.squadmate = ident.squadmate;
  s.name = ident.squadmate ? ident.pilot : ident.name;
  if(auto *h = combat.herc(id)) {
    s.kind = 0;
    s.readouts = h->health.components.readouts(h->table);
    s.shields_down = h->impact.shields_down;
    s.flyer = h->profile().field(78) != 0;
  } else if(actor.kind == actor_kind::flyer) {
    s.kind = 2;
  } else {
    auto const &type{structures.at(actor.type)};
    s.kind = type.vehicle ? 3 : 1;
    s.silhouette = type.silhouette;
  }
  return s;
}
void mfd_display::set_mode(int value) {
  changed = selection.select(value) || changed;
}
void mfd_display::select() {
  if(selection.selected == 0) {
    roster_cursor = (roster_cursor + 1) % roster.size();
  }
  if(selection.selected == 0 || selection.selected == 4) {
    latches[selection.selected == 4].scramble_requested = true;
  }
}
void mfd_display::draw(framebuffer &frame, cockpit_layout const &layout, mission_scene const &scene,
                       mission_combat const &combat, cockpit_instruments const &instruments, int16_t twist,
                       uint32_t now, int pressed) {
  if(selection.selected == 5) {
    auto area = layout.rect(952);
    area.left += 36;
    int width = area.right - area.left + 1;
    int height = area.bottom - area.top + 1;
    if(missile_frame.width() != width || missile_frame.height() != height) {
      missile_frame = framebuffer{width, height};
      changed = true;
    }
    bool paint = changed || missile_state.update(missile.tracked, false, missile.locked) == 1;
    if(paint) {
      changed = false;
      missile.now = now;
      auto picture = missile_state.paint(missile);
      rectangle whole{0, 0, width - 1, height - 1};
      if(picture.kind == missile_picture::world) {
        missile_frame.fill({0, 0, width - 2, height - 1}, logical[16]);
        if(render_missile) {
          render_missile(missile_frame, picture);
        }
        int x = (width - 1) / 2;
        int y = (height - 1) / 2;
        missile_frame.fill({0, y, width - 1, y}, logical[19]);
        missile_frame.fill({x, 0, x, height - 1}, logical[19]);
        draw_ellipse(missile_frame, {x, y}, y / 2, y / 2, logical[19]);
      } else {
        missile_frame.fill(whole, picture.background == 17 ? 17 : logical.at(picture.background));
        if(picture.kind != missile_picture::flash) {
          auto label{[&](int id, rectangle r, font const &face, int colour){
            if(colour) {
              missile_frame.fill(r, uint8_t(colour));
            }
            cockpit_label(missile_frame, face, strings.at(35).at(id).text, r, 2);
          }};
          if(picture.kind == missile_picture::ready) {
            label(1, {30, 42, 166, 62}, missile_red, 0);
          }
          label(picture.kind == missile_picture::ready ? 2 : 3, {30, 56, 166, 76}, missile_red, 0);
          label(4, {74, 84, 122, 104}, picture.lock_font == 3 ? comm_yellow : fonts[3],
                logical.at(picture.lock_background));
        }
      }
    }
    bitmap image{
        unsigned(width), unsigned(height), 0, {missile_frame.pixels().begin(), missile_frame.pixels().end()}};
    frame.image(image, area.left, area.top);
    instruments.draw_mfd_chrome(frame, layout, selection.selected, pressed);
    return;
  }
  bool due = now > refresh;
  if(due) {
    refresh = now + 30;
  }
  if(selection.selected == 3) {
    instruments.draw_scanner(frame, layout, twist, pressed);
    return;
  }
  if(selection.selected == 2) {
    auto r = layout.rect(952);
    r.left += 36;
    auto previous_clip = frame.clip();
    frame.clip(r);
    frame.fill(r, logical[19]);
    vec2<int32_t> centre{r.left + ((r.right - r.left) >> 1), r.top + ((r.bottom - r.top) >> 1)};
    auto const &actor{scene.actors.at(player)};
    draw_navigation_map(frame, terrain_map, map_bounds, {actor.position[0], actor.position[1]}, 200000,
                        actor.heading, centre);
    frame.fill({centre[0] - 2, centre[1], centre[0] + 2, centre[1]}, logical[16]);
    frame.fill({centre[0], centre[1] - 2, centre[0], centre[1] + 2}, logical[16]);
    frame.clip(previous_clip);
    instruments.draw_mfd_chrome(frame, layout, selection.selected, pressed);
    return;
  }
  if(selection.selected == 1) {
    instruments.draw_mfd_chrome(frame, layout, selection.selected, pressed);
    auto r = layout.rect(952);
    vec2<int> o{r.left + 36, r.top};
    auto saved = frame.clip();
    frame.clip({o[0], o[1], r.right, r.bottom});
    for(auto const &c : comm.paint(strings.at(0), pressed == 10)) {
      if(c[0] == 0) {
        frame.fill(shifted({c[2], c[3], c[4], c[5]}, o), uint8_t(c[1]));
      } else if(c[0] == 2) {
        frame.image(comm_plates.at(c[1]), o[0] + c[2], o[1] + c[3], true);
      } else {
        auto const &face{c[2] == 4 ? comm_off : c[2] == 2 ? comm_yellow : fonts[2]};
        auto const &text{strings[0].at(c[3]).text};
        auto area = shifted({10, 28 + c[1] * 14, 190, 42 + c[1] * 14}, o);
        cockpit_label(frame, face, text, area, 1);
        if(c[4] >= 0 && size_t(c[4]) < text.size()) {
          int x = area.left + face.text_width(std::string_view(text).substr(0, c[4]));
          int y = area.top + ((area.bottom - area.top) >> 1) + (face.ink_height >> 1) + 1 - face.ink_height;
          auto const &hotkey{(comm.flags[c[1]] & 1) ? comm_off : fonts[1]};
          frame.text(hotkey, std::string_view(text).substr(c[4], 1), x, y + hotkey.baseline);
        }
      }
    }
    frame.clip(saved);
    return;
  }
  size_t index = selection.selected == 4;
  auto &latch{latches[index]};
  auto &page{pages[index]};
  int parked = selection.selected == 0 ? int(roster[roster_cursor]) : combat.unit(player).target;
  auto paint{[&]{
    bool neutralised =
        latch.subject >= 0 && (combat.unit(latch.subject).destroyed || combat.unit(latch.subject).immobile);
    latch.retain(parked, neutralised, now);
    auto subject = read_subject(latch.subject, scene, combat);
    status_art art;
    if(subject.present && subject.kind == 0) {
      painted_stems[index] = identities[latch.subject].stem;
      art.diagram = &diagram(painted_stems[index]).diagram.views.at(2);
    } else if(subject.present && subject.kind <= 3) {
      int bank = subject.kind == 2 ? 3 : subject.kind == 3 ? 2 : 1;
      auto const &image{silhouettes[bank].at(subject.kind == 2 ? 0 : subject.silhouette)};
      art.silhouette_size = {int(image.width), int(image.height)};
    }
    paint_status(page, subject, art, scene.actors[player].position, {90, 26, 190, 116}, latch.scrambled,
                 logical, strings);
  }};
  if(changed) {
    paint();
    changed = false;
  }
  if(due) {
    latch.update_scramble(now);
    paint();
  }
  instruments.draw_mfd_chrome(frame, layout, selection.selected, pressed);
  auto panel = layout.rect(952);
  vec2<int> offset{panel.left + 36, panel.top};
  auto previous_clip = frame.clip();
  frame.clip({offset[0], offset[1], panel.right, panel.bottom});
  for(auto const &c : page.drawing) {
    auto r = shifted(c.area, offset);
    if(c.kind == 0) {
      frame.fill(r, c.colour);
    }
    if(c.kind == 1) {
      auto const &bank{c.bank ? silhouettes.at(c.bank) : diagram(painted_stems[index]).images};
      frame.image(bank.at(c.image), r.left, r.top, true);
    }
    if(c.kind == 3) {
      frame.fill({r.left, r.top, r.right, r.top}, c.colour);
      frame.fill({r.left, r.bottom, r.right, r.bottom}, c.colour);
      frame.fill({r.left, r.top, r.left, r.bottom}, c.colour);
      frame.fill({r.right, r.top, r.right, r.bottom}, c.colour);
    }
    if(c.kind == 2) {
      recolour_diagram(frame, r, c.key, c.colour, c.mode, logical[19]);
    }
  }
  std::array constexpr ys{16, 23, 32, 40, 49};
  for(size_t i{0}; i < page.labels.size(); ++i) {
    auto r = shifted({12, ys[i] * 2, 90, (ys[i] + 6) * 2}, offset);
    frame.fill(r, 17);
    cockpit_label(frame, fonts.at(int(page.labels[i].face) - 1), page.labels[i].text, r, 1);
  }
  frame.clip(previous_clip);
}
} // namespace earthsiege2

#include "cockpit_instruments.h"
#include <algorithm>
#include "render/bitmap_raster.h"
#include "render/line_raster.h"
#include "render/ui_primitives.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
namespace earthsiege2 {
auto scanner_range(int index)->int {
  std::array constexpr ranges{50000, 100000, 200000};
  return ranges.at(std::clamp(index, 0, 2));
}
void update_scanner(scanner_state &s, sensor_unit const &self, std::span<sensor_unit const> units) {
  s.contacts.clear();
  s.target = -1;
  s.passive = !self.active;
  auto angle = wrap_word(-self.heading);
  // The 2D transform uses Q14 and rounds each rotated component before plotting.
  int cos = model_cosine(angle);
  int sin = model_cosine(int(angle) - 16384);
  for(auto const &u : units) {
    if(u.id == self.id || u.destroyed || u.immobile || u.waiting ||
       (u.kind == combat_kind::structure && u.invulnerable) || (!u.radar && u.side != 0)) {
      continue;
    }
    int dx = wrap_long(int64_t(u.position[0]) - self.position[0]);
    int dy = wrap_long(int64_t(u.position[1]) - self.position[1]);
    int distance = std::max(fast_distance_2d(dx, dy), 1);
    if(distance >= scanner_range(s.range_index)) {
      continue;
    }
    int x = wrap_long((int64_t(dx) * cos - int64_t(dy) * sin + 8192) >> 14);
    int y = wrap_long(-((int64_t(dx) * sin + int64_t(dy) * cos + 8192) >> 14));
    bool hostile = u.side != 0;
    int colour = u.kind == combat_kind::herc ? (hostile ? 9 : 16)
                 : u.kind == combat_kind::aircraft ? (hostile ? 15 : 17)
                 : (u.kind == combat_kind::structure || u.kind == combat_kind::other) ? (hostile ? 12 : 6)
                                                                                      : 18;
    if(u.id == self.target) {
      s.target = int(s.contacts.size());
      s.metres = distance / 1000 * 6;
    }
    s.contacts.push_back({u.id, x, y, colour});
  }
}
void cockpit_label(framebuffer &frame, font const &face, std::string_view text, rectangle r, int align) {
  int width = face.text_width(text) - 2;
  int x = align == 2 ? r.left + ((r.right - r.left) >> 1) - (width >> 1)
          : align == 4 ? r.right - width
                       : r.left;
  int baseline = r.top + ((r.bottom - r.top) >> 1) + (face.ink_height >> 1) + 1;
  frame.text(face, text, x, baseline);
}
cockpit_instruments::cockpit_instruments(resource_store const &r)
    : weapons{read_bitmaps(r.read("hba/pweapons.hba"))},
      underlay{read_bitmaps(r.read("hba/wpn_dmg.hba"))},
      mfd{read_bitmaps(r.read("hba/mfd.hba"))},
      radar{read_bitmaps(r.read("hba/radar.hba"))},
      mfd_damage{read_bitmaps(r.read("hba/mfd_dmg.hba"))},
      white{read_font(r.read("hfn/white.hfn"))},
      grey{read_font(r.read("hfn/gray.hfn"))},
      green{read_font(r.read("hfn/green.hfn"))},
      dark{read_font(r.read("hfn/dark.hfn"))},
      strings{read_string_groups(r.read("str/strings0.str"))} {
  auto data = r.read("dat/colors.dat");
  binary_reader reader{data};
  for(auto &value : logical) {
    value = uint8_t(reader.integer<int16_t>());
  }
}
auto cockpit_instruments::caption(size_t group, size_t entry) const->std::string const & {
  return strings.at(group).at(entry).text;
}
auto weapon_display_name(weapon_state const &w, combat_catalog const &catalog)->std::string {
  static std::array constexpr names{
      "", "ATC20", "ATC35", "ATC50", "ATC75", "ATC100", "ELF", "EMP", "LAS100", "LAS200", "LAS300",
      "LAS400", "LAS500", "6", "8", "10", "24", "PBEAM", "ECM", "EMP", "PBEAM", "MISSL",
      "ELF2", "EMP2", "PBW2", "PLAS", "LAEW", "MINE", "MAGN", "TARG", "SHIELD", "TURBO", "ENERGY"};
  static std::array constexpr missiles{"SARH", "ARH", "ARM", "EO"};
  int kind = ammunition_kind(w, catalog.projectiles);
  return kind >= 0 && kind < 4 ? missiles[kind] : names.at(w.id);
}
auto weapon_gauge_pictures(herc_combat const &h, int range)
->std::array<weapon_gauge_picture, 10> {
  std::array<weapon_gauge_picture, 10> result{};
  auto partner = h.linked();
  for(size_t i{0}; i < h.weapons.size(); ++i) {
    auto const &w{h.weapons[i]};
    auto row = h.mounts[i].chain;
    if(!w.id || w.id == 27 || row >= result.size()) {
      continue;
    }
    result[row] = {int(i) == h.power.selected || partner == i, h.can_fire(i, range), h.in_group(i),
                   w.destroyed, !w.destroyed && ((w.id == 18 && h.ecm_enabled) ||
                                                (w.id == 31 && h.turbo_enabled)),
                   w.remaining_ammo >> 8,
                   w.id == 31 ? int(w.charge) : int(w.charge) * 1024 / 1200};
  }
  return result;
}
void cockpit_instruments::console(framebuffer &frame, cockpit_layout const &layout, herc_combat const &h,
                                  combat_catalog const &catalog, int range, bool track_hidden,
                                  std::span<weapon_panel_picture const> panels,
                                  std::span<weapon_gauge_picture const> gauges) const {
  auto current = gauges.empty() ? weapon_gauge_pictures(h, range) : std::array<weapon_gauge_picture, 10>{};
  if(gauges.empty()) {
    gauges = current;
  }
  for(size_t i{0}; i < h.weapons.size(); ++i) {
    auto const &w{h.weapons[i]};
    if(!w.id || w.id == 27) {
      continue;
    }
    int slot = h.mounts[i].chain;
    if(slot >= layout.words[4] || (!panels.empty() && !panels[slot].armed)) {
      continue;
    }
    auto r = layout.rect(20 + 16 * slot);
    int x = r.left;
    int y = r.top;
    auto const &gauge{gauges[slot]};
    bool pod = equipment_pod(w.id);
    bool ammo = ammunition_weapon(w.id);
    bool selected = gauge.selected;
    bool ready = gauge.ready;
    auto const &face{selected && !gauge.destroyed ? white : grey};
    frame.image(underlay.at(0), x, y, true);
    if(!pod) {
      frame.image(weapons.at(selected ? 0 : 1), x - 2, y - 2, true);
    }
    if(!panels.empty() && panels[slot].dark) {
      if(panels[slot].wipe >= 0) {
        frame.image(underlay.at(panels[slot].wipe), x, y, true);
      }
      continue;
    }
    // ChainedWeaponSelectGadget uses its own OFFLINE lamp, independent of selection
    // or fire-chain membership (v1.1 0x442772); disabled meters paint nothing.
    if((!pod && gauge.destroyed) || selected || (!pod && gauge.grouped)) {
      frame.image(weapons.at(gauge.destroyed && !pod ? 6 : ready ? 4 : 5), x + 12, y, true);
    }
    std::string name = weapon_display_name(w, catalog);
    if(gauge.destroyed) {
      name = caption(2, 0);
    } else if(pod && w.id != 31) {
      name = (" " + name + caption(3, 0)).substr(0, 11);
    } else {
      name = name.substr(0, 12);
    }
    bool toggle = pod && gauge.toggled;
    if(toggle) {
      frame.fill({x + (w.id == 31 ? 12 : 22), y + (w.id == 31 ? 2 : 0), x + (w.id == 31 ? 68 : 106), y + 10},
                 logical[12]);
    }
    cockpit_label(frame, selected ? green : grey, std::to_string((slot + 1) % 10),
                  {x + 4, y, x + 10, y + 10});
    if(gauge.destroyed && !pod) {
      cockpit_label(frame, grey, name, {x + 22, y, r.right, y + 10});
    } else {
      frame.text(toggle ? dark : face, name, x + 22, y + (toggle ? dark : face).ink_height);
    }
    if(ammo && !gauge.destroyed) {
      frame.text(face, std::to_string(gauge.count), x + 72, y + face.ink_height);
    } else if(!gauge.destroyed && (!pod || w.id == 31)) {
      draw_energy_meter(frame, {x + 72, y + 2, x + 106, y + 10},
                        panels.empty() ? gauge.charge * 1024 / (w.id == 31 ? 2500 : 1024)
                                       : panels[slot].charge,
                        !panels.empty() && w.id == 31 ? 2500 : 1024, false, {46, 32, 34});
    }
  }
  int front = h.health.shields.balance * 200 >> 10;
  for(int side{0}; side < 2; ++side) {
    auto r = layout.rect(664 + 16 * side);
    frame.fill(r, logical[19]);
    cockpit_label(frame, white, std::to_string(side ? 200 - front : front), r);
  }
  for(int i{0}; i < (track_hidden ? 2 : 3); ++i) {
    auto r = layout.rect(484 + 16 * i);
    bool lit = i == 2 && h.auto_track;
    frame.image(weapons.at(lit ? 3 : 2), r.left, r.top, true);
    cockpit_label(frame, lit ? dark : white, i ? caption(4, i) : std::string(h.fire_group + 1, 'I'), r);
  }
}
namespace {
struct mfd_button {
  int index;
  rectangle rect;
  int frame;
};
std::array constexpr scanner_buttons{mfd_button{8, {4, 36, 30, 45}, 7}, mfd_button{9, {4, 47, 30, 56}, 7},
                                     mfd_button{11, {4, 14, 30, 23}, 9}, mfd_button{12, {4, 25, 30, 34}, 9}};
auto inset(cockpit_layout const &layout)->vec2<int> {
  auto r = layout.rect(952);
  return {r.left + 36, r.top};
}
auto relative(rectangle r, vec2<int> o)->rectangle {
  return {o[0] + 2 * r.left, o[1] + 2 * r.top, o[0] + 2 * r.right, o[1] + 2 * r.bottom};
}
} // anonymous namespace
auto cockpit_instruments::scanner_button(cockpit_layout const &layout, int x, int y) const->int {
  for(auto b : scanner_buttons) {
    if(relative(b.rect, inset(layout)).contains(x, y)) {
      return b.index;
    }
  }
  return -1;
}
auto cockpit_instruments::mfd_button(cockpit_layout const &layout, int x, int y, int mode) const->int {
  auto o = inset(layout);
  for(int i{0}; i < 6; ++i) {
    if(relative({-16, 1 + i * 10, -2, 8 + i * 10}, o).contains(x, y)) {
      return i;
    }
  }
  if((mode == 0 || mode == 4) && relative({50, 2, 95, 11}, o).contains(x, y)) {
    return 7;
  }
  if(mode == 1 && relative({50, 2, 95, 11}, o).contains(x, y)) {
    return 10;
  }
  if(mode == 3) {
    return scanner_button(layout, x, y);
  }
  return -1;
}
void cockpit_instruments::draw_mfd_chrome(framebuffer &frame, cockpit_layout const &layout, int mode,
                                          int pressed) const {
  auto o = inset(layout);
  if(mode == 0 || mode == 1 || mode == 3 || mode == 4) {
    auto clip = frame.clip();
    if(mode == 3 && scanner.backdrop_offset) {
      frame.clip({clip.left, clip.top + scanner.backdrop_offset, clip.right, clip.bottom + scanner.backdrop_offset});
    }
    frame.image(mfd.at(mode == 3 ? 2 : 1), o[0], o[1], true);
    frame.clip(clip);
  }
  for(int i{0}; i < 6; ++i) {
    auto r = relative({-16, 1 + i * 10, -2, 8 + i * 10}, o);
    frame.image(mfd.at(i == mode ? 4 : 3), r.left, r.top, true);
    cockpit_label(frame, i == mode ? dark : white, "F" + std::to_string(i + 1), r);
  }
  cockpit_label(frame, white, caption(5, mode), relative({4, 0, 40, 9}, o), 1);
  if(mode == 0 || mode == 1 || mode == 4) {
    int button = mode == 1 ? 10 : 7;
    auto r = relative({50, 2, 95, 11}, o);
    frame.image(mfd.at(pressed == button ? 6 : 5), r.left, r.top, true);
    cockpit_label(frame, white, caption(5, button), r);
  }
}
void cockpit_instruments::draw_mfd_interruption(framebuffer &frame, cockpit_layout const &layout, int scanner,
                                                int wipe) const {
  auto p = inset(layout);
  if(scanner >= 0) {
    frame.image(radar.at(scanner), p[0] + 76, p[1] + 2, true);
  }
  if(wipe >= 0) {
    frame.image(mfd_damage.at(wipe), p[0], p[1], true);
  }
}
// Win95 1.1 43f2d8. With the scanner page hidden the HUD repeats its
// contacts at a smaller radius, positioned by the cockpit layout.
void cockpit_instruments::draw_repeater(framebuffer &frame, cockpit_layout const &layout, int16_t twist) const {
  constexpr int radius = 46;
  auto origin = layout.point(1196);
  int cx = origin[0] + radius, cy = origin[1] + radius;
  draw_ellipse(frame, {cx, cy}, radius, radius, logical[9]);
  for(int delta : {-0x2000, 0x2000}) {
    auto angle = twist + delta;
    int dx = (radius * model_cosine(angle - 0x4000) + 8192) >> 14;
    int dy = (-radius * model_cosine(angle) + 8192) >> 14;
    draw_line(frame, {cx, cy}, {cx + dx, cy + dy}, frame.clip(), logical[9]);
  }
  frame.image(mfd.at(18), cx - 6, cy, true);
  int scale = scanner_range(scanner.range_index) / radius;
  for(auto const &c : scanner.contacts) {
    vec2<int> point{cx + c.x / scale, cy + c.y / scale};
    draw_ellipse(frame, point, 2, 2, logical[19], true);
    draw_ellipse(frame, point, 1, 1, logical.at(c.colour), true);
  }
  if(scanner.target >= 0) {
    auto const &c{scanner.contacts.at(scanner.target)};
    frame.image(mfd.at(16), cx + c.x / scale - 4, cy + c.y / scale - 4, true);
  }
}

void cockpit_instruments::draw_scanner(framebuffer &frame, cockpit_layout const &layout, int16_t twist,
                                       int pressed, int startup_frame) const {
  auto o = inset(layout);
  auto blit{[&](int image, int x, int y){frame.image(mfd.at(image), o[0] + x * 2, o[1] + y * 2, true);}};
  auto label{[&](font const &face, std::string_view text, rectangle r, int align = 2){
    cockpit_label(frame, face, text, relative(r, o), align);
  }};
  draw_mfd_chrome(frame, layout, 3);
  for(auto b : scanner_buttons) {
    bool selected =
        (b.index == 11 && scanner.passive_button) || (b.index == 12 && !scanner.passive_button) || b.index == pressed;
    blit(b.frame + selected, b.rect.left, b.rect.top);
    // RANGE and TARGET keep their white lettering when depressed.
    label(selected && b.index >= 11 ? dark : white, caption(5, b.index), b.rect);
  }
  if(startup_frame >= 0) {
    frame.image(radar.at(startup_frame), o[0] + 76, o[1] + 2, true);
    return;
  }
  int cx = o[0] + 130;
  int cy = o[1] + 56;
  frame.fill({o[0] + 76, o[1] + 2, o[0] + 76 + int(mfd[14].width) - 1, o[1] + 2 + int(mfd[14].height) - 1},
             17);
  draw_rotated_bitmap(frame, mfd[15], {cx, cy}, wrap_word(twist - 0x6000));
  blit(14, 38, 1);
  int scale = scanner_range(scanner.range_index) / 25 / 2;
  if(scanner.passive && scanner_range(scanner.range_index) > 140000) {
    draw_ellipse(frame, {cx, cy}, 140000 / scale, 140000 / scale, logical[11]);
  }
  blit(17, 64, 3);
  blit(18, 62, 28);
  for(auto const &c : scanner.contacts) {
    frame.fill({cx + c.x / scale, cy + c.y / scale, cx + c.x / scale + 1, cy + c.y / scale + 1},
               logical.at(c.colour));
  }
  if(scanner.target >= 0) {
    auto const &c{scanner.contacts.at(scanner.target)};
    frame.image(mfd[16], cx + c.x / scale - 4, cy + c.y / scale - 4, true);
  }
  auto readout{[&](rectangle r, std::string const &text, int align){
    frame.fill(relative(r, o), 17);
    label(green, text, r, align);
  }};
  auto number{[](int value){
    auto s = std::to_string(value);
    return std::string(s.size() < 4 ? 4 - s.size() : 0, '0') + s;
  }};
  readout({38, 51, 50, 56}, caption(30, 0), 1);
  readout({79, 1, 95, 6}, number(scanner_range(scanner.range_index) / 1000 * 6), 4);
  readout({38, 1, 50, 6}, caption(31, 0), 1);
  readout({79, 51, 95, 56}, number(scanner.metres), 4);
}
} // namespace earthsiege2

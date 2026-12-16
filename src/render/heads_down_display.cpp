#include "heads_down_display.h"
#include <algorithm>
#include <utility>
#include "render/cockpit_instruments.h"
#include "render/line_raster.h"
#include "render/mfd_status.h"
#include "render/ui_primitives.h"
#include "simulation/fixed_math.h"
namespace earthsiege2 {
namespace {
void border(framebuffer &f, rectangle r, uint8_t c) {
  f.fill({r.left, r.top, r.right, r.top}, c);
  f.fill({r.left, r.bottom, r.right, r.bottom}, c);
  f.fill({r.left, r.top, r.left, r.bottom}, c);
  f.fill({r.right, r.top, r.right, r.bottom}, c);
}
auto xy(vec3<int32_t> p)->vec2<int32_t> {
  return {p[0], p[1]};
}
auto strict(rectangle r, vec2<int32_t> p)->bool {
  return p[0] > r.left && p[0] < r.right && p[1] > r.top && p[1] < r.bottom;
}
std::array<int, 3> constexpr slot_colours{12, 15, 26};
} // anonymous namespace
heads_down_display::heads_down_display(resource_store const &r, mission_script const &script,
                                       mission_scene const &s, mission_runtime &w,
                                       squad_communications &radio_, cockpit_layout const &l)
    : resources{r},
      scene{s},
      world{w},
      radio{radio_},
      layout{l},
      player{w.player()},
      screen{l.rect(1228)},
      column{l.rect(1244)},
      damage_column{l.rect(1260)},
      strings{read_string_groups(r.read("str/strings0.str"))},
      plates{read_bitmaps(r.read("hba/hdd.hba"))},
      icons{read_bitmaps(r.read("hba/icons.hba"))},
      damage{r} {
  static std::array constexpr names_{"cpblue", "cpgreen", "cpred", "cpylw", "cpon", "cppress", "cpoff",
                                     "cpgrey", "cpblack", "cporange", "white", "gray", "dark"};
  for(size_t i{0}; i < faces.size(); ++i) {
    faces[i] = read_font(r.read("hfn/" + std::string(names_[i]) + ".hfn"));
  }
  binary_reader colours{r.read("dat/colors.dat")};
  for(auto &c : logical) {
    c = uint8_t(colours.integer<int16_t>());
  }
  for(int i{0}; i < 15; ++i) {
    buttons[i] = l.rect(1292 + i * 16);
  }
  map_area = {screen.left + 8, screen.top + 4, column.left - 8, screen.bottom - 4};
  map.configure(mission_map_bounds(script),
                {(map_area.right - map_area.left) / 2, (map_area.bottom - map_area.top) / 2});
  terrain_map = build_navigation_map(scene.ground, map.bounds);
  subjects.fill(-1);
  subjects[0] = int(player);
  names[0] = text(17);
  names[4] = text(18);
  for(int slot{0}; slot < 3; ++slot) {
    subjects[slot + 1] = radio.actor(slot);
    names[slot + 1] = radio.name(slot);
  }
  auto source = world.rules().route(scene.actors[player].group);
  for(size_t i{1}; i < source.size() && i <= 9; ++i) {
    route.push_back(source[i]);
  }
  auto structures = read_structure_types(r.read("dat/bases.dat"));
  for(auto const &u : world.combat().ordered_units()) {
    marker m;
    m.actor = u.id;
    m.colour = logical[u.side ? 9 : 5];
    if(u.kind == combat_kind::herc) {
      m.frame = u.side ? 24 : 33;
      m.extent = 10;
      if(size_t(u.id) == player) {
        m.frame = 42;
      } else {
        for(int i{0}; i < 3; ++i) {
          if(subjects[i + 1] == u.id) {
            m.frame = 51 + i * 9;
            m.colour = logical[slot_colours[i]];
          }
        }
      }
    } else if(u.kind == combat_kind::aircraft) {
      m.frame = u.side ? 15 : 6;
      m.extent = 10;
    } else {
      auto const &t{structures.at(scene.actors[u.id].type)};
      m.ranged = true;
      static std::array constexpr listed{1, 2, 6, 7, 10, 11, 15, 19, 20, 21, 22, 23, 24, 26, 28};
      if(t.vehicle) {
        m.frame = u.side ? 89 : 88;
        m.extent = 6;
        m.nominal = 3;
      } else if(std::ranges::find(listed, t.silhouette) != listed.end()) {
        m.frame = u.side ? 5 : 3;
        m.extent = 14;
        m.nominal = 7;
      } else {
        m.frame = u.side ? 4 : 2;
        m.extent = 18;
        m.nominal = 18;
        if(u.side) {
          m.colour = 4;
        }
      }
    }
    markers.push_back(m);
  }
  // BuildMapMarkers walks the structure, HERC and flyer pools in that order.
  // Each pool's reverse walk restores creation order within its class.
  auto marker_class{[&](marker const &m){
    auto kind = scene.actors[m.actor].kind;
    return kind == actor_kind::structure ? 0 : kind == actor_kind::herc ? 1 : 2;
  }};
  std::ranges::stable_sort(markers, [&](auto const &a, auto const &b){
    return marker_class(a) < marker_class(b);
  });
}
auto heads_down_display::text(int g, int i) const->std::string const& {
  return strings.at(g).at(i).text;
}
void heads_down_display::set_page(int p) {
  page_ = std::clamp(p, 0, 1);
  order_outlines.fill(-1);
  previous_order = -1;
  pressed = -1;
  page_repaint = 2;
  map_dirty = true;
}
void heads_down_display::select_pilot(int slot) {
  orders_repaint = true;
  if(selected_pilot >= 0 && selected_order >= 0) {
    current_picks[selected_pilot].held = false;
    selected_order = -1;
    ready = false;
    chosen_unit = -1;
    prompt_visible = false;
  }
  if(selected_pilot >= 0) {
    indicator_colours[selected_pilot] = logical[13];
  }
  selected_pilot = slot;
  if(slot >= 0) {
    indicator_colours[slot] = logical[15];
    pending_acknowledgement = slot;
  }
}
void heads_down_display::select_order(int verb) {
  if(selected_pilot < 0) {
    warning_prompt = 0;
    warning_periods = 6;
    prompt_visible = true;
    return;
  }
  selected_order = verb;
  ready = verb < 11 || verb > 14;
  prompt_visible = !ready;
  if(prompt_visible) {
    warning_prompt = verb == 11 ? 3 : 2;
  }
}
void heads_down_display::transmit() {
  if(selected_pilot < 0 || selected_order < 10 || !ready) {
    warning_prompt = selected_order >= 11 && selected_order <= 14 ? (selected_order == 11 ? 3 : 2)
                       : selected_pilot < 0 ? 0
                                                                  : 1;
    warning_periods = 6;
    prompt_visible = true;
    return;
  }
  squad_command c{
    .verb = int16_t(selected_order),
    .issuer = player
  };
  if(selected_order >= 11 && selected_order <= 14) {
    saved_picks[selected_pilot] = current_picks[selected_pilot];
    auto const &p{current_picks[selected_pilot]};
    c.point = p.point;
    c.subject = p.unit;
  } else {
    saved_picks[selected_pilot].held = false;
  }
  current_picks[selected_pilot].held = false;
  world.ai().send_command(subjects[selected_pilot + 1], c);
  // The transmit path (431653) withdraws this pilot's "standing by" line.
  // MessagePort decides whether an acknowledgement is already in progress.
  if(pending_acknowledgement == selected_pilot) {
    pending_acknowledgement = -1;
  }
  radio.port.withdraw(0x22, selected_pilot);
  select_pilot(-1);
}
void heads_down_display::cancel() {
  if(selected_pilot >= 0) {
    current_picks[selected_pilot].held = false;
  }
  selected_order = -1;
  chosen_unit = -1;
  ready = false;
  select_pilot(-1);
}
void heads_down_display::select_subject(int step) {
  do {
    subject_ = (subject_ + step + 5) % 5;
  } while(subject_ != 0 && subject_ != 4 && subjects[subject_] < 0);
}
void heads_down_display::post_acknowledgement(uint32_t now) {
  // The command is read in Sim_MainTick. The HDD posts the reply on the
  // following cockpit update, using that frame's clock (435d03 -> 434ed2).
  if(pending_acknowledgement >= 0) {
    radio.post(0x22, subjects[pending_acknowledgement + 1], now);
    pending_acknowledgement = -1;
  }
}
void heads_down_display::sensor_state(bool value) {
  map_dirty |= dark != value;
  if(!dark && pending_button >= 0) {
    int button = std::exchange(pending_button, -1);
    activate(button);
  }
  dark = value;
}
void heads_down_display::activate(int widget) {
  if(widget < 0 || widget >= 15) {
    return;
  }
  if(widget < 2) {
    pending_button = -1;
    set_page(widget);
    return;
  }
  if(dark) {
    pending_button = widget;
    return;
  }
  pending_button = -1;
  if(widget >= 10 && widget <= 12) {
    int slot = widget - 10;
    if(page_ != 0) {
      set_page(0);
    }
    if(subjects[slot + 1] >= 0 && !world.combat().unit(subjects[slot + 1]).destroyed &&
       selected_pilot != slot) {
      select_pilot(slot);
    }
    return;
  }
  if(widget == 13) {
    transmit();
    return;
  }
  if(widget == 14) {
    cancel();
    return;
  }
  if(page_ == 0) {
    // At the edge a blocked pan leaves the map cached until its timed refresh.
    auto pan = map.pan;
    auto scale = map.scale;
    if(widget == 2 || widget == 3) {
      map.move(1, widget == 2 ? 1 : -1);
    }
    if(widget == 4 || widget == 5) {
      map.move(0, widget == 4 ? -1 : 1);
    }
    if(widget == 6 || widget == 7) {
      map.zoom(widget == 7);
    }
    map_dirty |= map.pan != pan || map.scale != scale;
  } else {
    if(widget == 2 || widget == 3) {
      category_ = (category_ + (widget == 2 ? 1 : 2)) % 3;
    }
    if(widget == 4 || widget == 5) {
      select_subject(widget == 4 ? -1 : 1);
    }
  }
}
auto heads_down_display::hit(vec2<int32_t> p) const->int {
  if(page_ == 0 && column.contains(p[0], p[1])) {
    return 15;
  }
  if(page_ == 0 && map_area.contains(p[0], p[1])) {
    return 16;
  }
  for(int i{0}; i < 15; ++i) {
    bool visible =
        i < 6 || (page_ == 0 && (i < 8 || i >= 13)) || (i >= 10 && i <= 12 && subjects[i - 9] >= 0);
    if(visible && buttons[i].contains(p[0], p[1])) {
      return i;
    }
  }
  return -1;
}
auto heads_down_display::unit_at(vec2<int32_t> p) const->int {
  for(auto const &u : world.combat().ordered_units()) {
    auto v = map.project(xy(u.position), {map_area.left, map_area.top});
    if(std::abs(v[0] - p[0]) < 5 && std::abs(v[1] - p[1]) < 5) {
      return u.id;
    }
  }
  return -1;
}
void heads_down_display::pick_at(vec2<int32_t> p) {
  map_dirty = true;
  int id = unit_at(p);
  if(selected_pilot < 0 || selected_order < 11 || selected_order > 14) {
    for(int i{0}; i < 3; ++i) {
      if(id >= 0 && id == subjects[i + 1]) {
        select_pilot(i);
        return;
      }
    }
    return;
  }
  auto &pick{current_picks[selected_pilot]};
  if((selected_order == 11 || selected_order == 12) && id >= 0 &&
     world.combat().unit(id).side == (selected_order == 11 ? 1 : 0)) {
    pick.unit = chosen_unit = id;
    pick.held = ready = true;
    prompt_visible = false;
    if(radio.tone) {
      radio.tone(20);
    }
  } else if(selected_order != 11) {
    auto v = map.unproject(p, {map_area.left, map_area.top});
    pick = {
      .point = {v[0], v[1], 0},
      .unit = -1,
      .held = true
    };
    ready = true;
    prompt_visible = false;
    if(radio.tone) {
      radio.tone(20);
    }
  }
}
void heads_down_display::click(vec2<int32_t> p, bool twice) {
  int control = hit(p);
  if(control < 15) {
    activate(control);
    return;
  }
  if(control == 16) {
    pick_at(p);
    return;
  }
  int pitch = (column.bottom - column.top) / 9;
  for(int row{0}; row < 8; ++row) {
    rectangle r{column.left, column.top + (row + 1) * pitch, column.right,
                column.top + (row + 1) * pitch + 14};
    if(strict(r, p)) {
      if(selected_order != row + 10) {
        select_order(row + 10);
      } else if(twice) {
        transmit();
        if(radio.tone) {
          radio.tone(17);
        }
      }
      return;
    }
  }
}
void heads_down_display::cycle_unit() {
  if(selected_pilot < 0 || selected_order < 11 || selected_order > 14) {
    return;
  }
  if(selected_order <= 12) {
    auto units = world.combat().ordered_units();
    int start{-1};
    for(size_t i{0}; i < units.size(); ++i) {
      if(units[i].id == chosen_unit && units[i].side == (selected_order == 11)) {
        start = int(i);
      }
    }
    for(size_t step{1}; step <= units.size(); ++step) {
      auto const &u{units[(start + step) % units.size()]};
      auto p = map.project(xy(u.position), {map_area.left, map_area.top});
      if(u.side != (selected_order == 11) || u.destroyed || !u.descriptor || !map_area.contains(p[0], p[1])) {
        continue;
      }
      if(u.side && !known_contact(world.combat().unit(player), u)) {
        continue;
      }
      chosen_unit = u.id;
      break;
    }
  }
  if(chosen_unit >= 0) {
    auto &p{current_picks[selected_pilot]};
    p.unit = chosen_unit;
    p.held = ready = true;
    prompt_visible = false;
    if(radio.tone) {
      radio.tone(26);
    }
  }
}
void heads_down_display::key_button(int widget, uint32_t now) {
  activate(widget);
  flash_deadlines[widget] = now + 10;
  flash_active[widget] = true;
}
auto heads_down_display::key(int code, vec2<int32_t> pointer, uint32_t now)->bool {
  static std::array constexpr keycodes{0x48, 0x50, 0x4b, 0x4d, 0x4a, 0x4e};
  auto at = std::ranges::find(keycodes, code);
  if(at != keycodes.end()) {
    key_button(2 + int(at - keycodes.begin()), now);
    return true;
  }
  if(code == 0xc || code == 0xd) {
    key_button(code == 0xc ? 6 : 7, now);
    return true;
  }
  if(code >= 2 && code <= 4) {
    key_button(10 + code - 2, now);
    return true;
  }
  if(code == 0x1f || code == 0x17 || code == 0x11) {
    set_page(1);
    category_ = code == 0x1f ? 0 : code == 0x17 ? 1 : 2;
    return true;
  }
  if(page_ != 0) {
    return false;
  }
  static std::array constexpr orderkeys{0x20, 0x1e, 0x21, 0x14, 0x22, 0x18, 0x2e, 0x12};
  at = std::ranges::find(orderkeys, code);
  if(at != orderkeys.end()) {
    int verb = 10 + int(at - orderkeys.begin());
    if(selected_order != verb) {
      select_order(verb);
    }
    return true;
  }
  if(code == 0x33 || code == 0x34) {
    if(selected_order >= 10) {
      select_order(10 + (selected_order - 10 + (code == 0x33 ? 7 : 1)) % 8);
    }
    return true;
  }
  if(code == 0x0f) {
    cycle_unit();
    if(radio.tone) {
      radio.tone(chosen_unit >= 0 ? 26 : 27);
    }
    return true;
  }
  if(code == 0x1c) {
    if(selected_order >= 11 && selected_order <= 14) {
      if(selected_order <= 12 && chosen_unit >= 0) {
        pointer = map.project(xy(world.combat().unit(chosen_unit).position), {map_area.left, map_area.top});
      }
      if(selected_order != 11 || chosen_unit >= 0) {
        pick_at(pointer);
      }
    }
    return true;
  }
  if(code == 0x2d) {
    key_button(13, now);
    return true;
  }
  if(code == 0xe) {
    key_button(14, now);
    return true;
  }
  if(code == 0x4c) {
    // Native KeyDispatch only clears the offsets; the next timed repaint
    // installs them. The key does not invalidate the map immediately.
    map.pan = {};
    return true;
  }
  return false;
}
void heads_down_display::draw_marker(framebuffer &frame, marker &m, bool selected) {
  auto const &u{world.combat().unit(m.actor)};
  if((u.side && (u.destroyed || u.immobile)) || (!u.radar && (u.side || u.waiting))) {
    return;
  }
  auto centre = map.project(xy(u.position), {map_area.left, map_area.top});
  m.last = centre;
  m.placed = true;
  if(selected && selected_pilot >= 0) {
    auto const &cur{current_picks[selected_pilot]};
    auto const &saved{saved_picks[selected_pilot]};
    auto const &p{cur.held ? cur : saved};
    if(p.held) {
      auto pos = p.unit >= 0 ? world.combat().unit(p.unit).position : p.point;
      bool hidden =
          cur.held && p.unit >= 0 && world.combat().unit(p.unit).side && !world.combat().unit(p.unit).radar;
      if(!hidden) {
        draw_line(frame, centre, map.project(xy(pos), {map_area.left, map_area.top}), map_area,
                  uint8_t(logical[slot_colours[selected_pilot]] - (cur.held ? 0 : 1)));
      }
    }
    if(blink) {
      return;
    }
  }
  int kind = u.kind == combat_kind::herc ? 0
             : u.kind == combat_kind::aircraft ? 2
             : u.kind == combat_kind::other ? 3
                                               : 1;
  auto distance = fast_distance({u.position[0] - map.centre[0], u.position[1] - map.centre[1], -map.scale});
  auto paint = paint_heads_down_marker({m.frame, kind, m.extent, m.nominal, uint16_t(u.heading), u.destroyed,
                                        u.active, distance, map.scale, centre},
                                       icons);
  m.half = paint.half;
  for(auto const &c : paint.commands) {
    if(c[0] == 0) {
      frame.image(icons.at(c[1]), c[2], c[3], true);
    } else {
      rectangle r{c[2], c[3], c[4], c[5]};
      if(c[0] == 2) {
        int radius = (r.right - r.left) / 2;
        draw_ellipse(frame, {r.left + radius, r.top + radius}, radius, radius, uint8_t(m.colour));
      } else if(c[1] == 4) {
        border(frame, r, uint8_t(m.colour));
      } else {
        frame.fill(r, logical[16]);
      }
    }
  }
}
void heads_down_display::map_page(framebuffer &frame, uint32_t now, std::optional<vec3<int32_t>> nav) {
  bool repaint = !map_cached || map_dirty;
  if(page_repaint) {
    --page_repaint;
  } else if(now > next_blink) {
    blink = !blink;
    next_blink = now + 30;
    if(warning_periods && !--warning_periods) {
      prompt_visible = false;
    }
    repaint = true;
  }
  if(repaint) {
    map.follow(xy(world.combat().unit(player).position));
  }
  if(selected_pilot >= 0) {
    auto &a{saved_picks[selected_pilot]};
    auto &b{current_picks[selected_pilot]};
    if(a.unit >= 0 && ((a.held && world.combat().unit(a.unit).destroyed) ||
                       (b.held && b.unit >= 0 && world.combat().unit(b.unit).destroyed))) {
      a.held = b.held = false;
    }
  }
  frame.fill(screen, logical[19]);
  frame.clip(map_area);
  if(!repaint) {
    for(int y = map_area.top; y <= map_area.bottom; ++y) {
      for(int x = map_area.left; x <= map_area.right; ++x) {
        frame.pixel(x, y, saved_map.pixels()[size_t(y) * 640 + x]);
      }
    }
  } else if(!dark) {
    draw_navigation_map(frame, terrain_map, map.bounds, map.centre, map.scale, 0,
                        {map_area.left + map.half[0], map_area.top + map.half[1]});
    auto origin = map.project({0, 0}, {map_area.left, map_area.top}),
         end = map.project({3200000, 3200000}, {map_area.left, map_area.top});
    int span = end[0] - origin[0];
    // The grid multiplies by the line number before shifting by four.
    // Rounding the step once accumulates a visible error across the map.
    if(span > 0) {
      for(int axis{0}; axis < 2; ++axis) {
        int low = axis ? map_area.top : map_area.left;
        int high = axis ? map_area.bottom : map_area.right;
        auto line{[&](int at){
          if(axis) {
            frame.fill({map_area.left, at, map_area.right, at}, logical[11]);
          } else {
            frame.fill({at, map_area.top, at, map_area.bottom}, logical[11]);
          }
        }};
        for(int i{0}, at = origin[axis]; at < high;
            at = origin[axis] + (wrap_long(int64_t(++i) * span) >> 4)) {
          line(at);
        }
        for(int i{-1}, at = origin[axis] - (span >> 4); at > low;
            at = origin[axis] + (wrap_long(int64_t(--i) * span) >> 4)) {
          line(at);
        }
      }
    }
    auto a = map.project({map.bounds.left, map.bounds.bottom}, {map_area.left, map_area.top});
    auto b = map.project({map.bounds.right, map.bounds.top}, {map_area.left, map_area.top});
    border(frame, {a[0], a[1], b[0], b[1]}, logical[9]);
    for(size_t i{0}; i < route.size(); ++i) {
      auto p = map.project(xy(route[i]), {map_area.left, map_area.top});
      frame.image(icons.at(78 + i), p[0] - 9, p[1] - 9, true);
    }
    int held = selected_pilot >= 0 ? subjects[selected_pilot + 1] : int(player);
    auto selected_box{[&](marker const &m){
      if(m.actor == chosen_unit && m.placed) {
        border(
            frame,
            {m.last[0] - m.half - 2, m.last[1] - m.half - 2, m.last[0] + m.half + 1, m.last[1] + m.half + 1},
            logical[16]);
      }
    }};
    marker *last{nullptr};
    for(auto &m : markers) {
      if(m.actor == held) {
        last = &m;
      } else {
        draw_marker(frame, m, false);
      }
    }
    if(nav) {
      auto p = map.project(xy(*nav), {map_area.left, map_area.top});
      frame.image(icons.at(87), p[0] - 4, p[1] - 4, true);
    }
    if(last) {
      draw_marker(frame, *last, true);
    }
    // The picked unit's outline is drawn after every marker, including the
    // selected pilot, so an overlapping marker cannot cover it.
    for(auto const &m : markers) {
      selected_box(m);
    }
  }
  if(repaint) {
    saved_map = frame;
    map_cached = true;
    map_dirty = false;
  }
  frame.clip({0, 0, 639, 479});
  int pitch = (column.bottom - column.top) / 9;
  rectangle banner{column.left, column.top, column.right, column.top + 14};
  // The message label starts empty. Orders needing a map pick install a
  // prompt; ordinary pilot selection does not populate it.
  int prompt = prompt_visible ? warning_prompt : -1;
  if(prompt >= 0) {
    frame.fill(banner, logical[14]);
    cockpit_label(frame, faces[2], text(32, prompt), banner, 2);
  }
  // RefreshOrders repaints the labels without erasing the old selection.
  // The next ordinary update clears that outline through its previous-order field.
  if(!orders_repaint && previous_order != selected_order) {
    if(previous_order >= 10) {
      order_outlines[previous_order - 10] = 4;
    }
    previous_order = selected_order;
  }
  for(int row{0}; row < 8; ++row) {
    rectangle r{column.left + 5, column.top + (row + 1) * pitch, column.right,
                column.top + (row + 1) * pitch + 14};
    bool selected = !dark && selected_order == row + 10;
    if(selected) {
      frame.fill({column.left, r.top + 3, column.left + 1, r.bottom - 3}, logical[15]);
    }
    if(selected) {
      order_outlines[row] = (pressed == 13 || flash_painted[13]) ? 3 : 2;
    }
    if(order_outlines[row] >= 0) {
      frame.image(plates.at(order_outlines[row]), column.left, r.top, true);
    }
    int font = selected ? 3 : !dark && selected_pilot >= 0 ? 1 : 0;
    auto const &entry{strings[0][row + 10]};
    cockpit_label(frame, faces[font], entry.text, r, 1);
    if(!dark && selected_pilot >= 0 && !entry.attributes.empty()) {
      size_t hot = entry.attributes[0];
      if(hot < entry.text.size()) {
        r.left += faces[font].text_width(std::string_view(entry.text).substr(0, hot));
        cockpit_label(frame, faces[2], std::string_view(entry.text).substr(hot, 1), r, 1);
      }
    }
  }
  orders_repaint = false;
}
void heads_down_display::damage_page(framebuffer &frame) {
  if(dark) {
    frame.fill(screen, logical[3]);
    return;
  }
  int id = subjects[subject_];
  damage_detail_subject subject;
  if(id >= 0) {
    auto const &h{*world.combat().herc(id)};
    auto const &model{scene.actors[id].model};
    subject.stem = model.substr(4, model.size() - 8);
    subject.flyer = h.profile().field(78) != 0;
    subject.readings = h.health.components.readouts(h.table);
    for(size_t i{0}; i < h.mounts.size(); ++i) {
      auto const &w{h.weapons[i]};
      subject.mounts.push_back({h.mounts[i].slot,
                                w.id ? world.combat().catalog.weapons.at(w.id).damage_icon : -1,
                                w.id ? weapon_display_name(w, world.combat().catalog) : std::string{}});
    }
  }
  damage.draw(frame, screen, damage_column, category_, id >= 0 ? &subject : nullptr, subject_,
              names[subject_], world.combat().unit(player).target >= 0);
}
void heads_down_display::comm_boxes(framebuffer &frame) {
  for(int i{0}; i < 3; ++i) {
    int id = subjects[i + 1];
    auto r = buttons[10 + i];
    if(id < 0) {
      frame.fill({r.left + 1, r.top + 1, r.right - 1, r.bottom - 1}, logical[19]);
      continue;
    }
    frame.fill(r, logical[19]);
    auto pic = radio.box_picture(i);
    if(pic.image) {
      auto old = frame.clip();
      frame.clip(r);
      draw_rotated_bitmap(frame, *pic.image, {r.left + pic.offset[0], r.top + pic.offset[1]}, 0,
                           {int(pic.image->width) * 2, int(pic.image->height) * 2});
      frame.clip(old);
    } else {
      auto const &h{*world.combat().herc(id)};
      auto readings = h.health.components.readouts(h.table);
      int damage{0};
      for(int k{1}; k < 20; ++k) {
        damage += readings[k];
      }
      int condition = diagram_condition(damage / 19);
      auto const &p{world.ai().state(id).policy};
      int objective{0};
      if(p.brain.index >= 0) {
        auto const &d{descriptor(p.brain.family, p.brain.index)};
        objective = d.comm;
        auto const &u{world.combat().unit(id)};
        if(!u.immobile && !u.destroyed && objective != 5 && !(d.mask & 2)) {
          if(p.standing == 1) {
            objective = 1;
          } else if(p.standing == 2) {
            objective = 2;
          } else if(p.standing == 3 || p.standing == 6) {
            objective = 4;
          }
        }
      }
      cockpit_label(frame, faces[0], text(33),
                    {r.left, r.top + 32, r.right, r.top + 32 + int(faces[2].height)}, 2);
      cockpit_label(frame, faces[2], text(28, condition),
                    {r.left, r.top + 48, r.right, r.top + 48 + int(faces[2].height)}, 2);
      cockpit_label(frame, faces[0], text(33, 1),
                    {r.left, r.top + 64, r.right, r.top + 64 + int(faces[2].height)}, 2);
      cockpit_label(frame, faces[2], text(40, std::clamp(objective, 0, 7)),
                    {r.left, r.top + 80, r.right, r.top + 80 + int(faces[2].height)}, 2);
    }
    rectangle name{r.left + 4, r.top + 8, r.right - 4, r.top + 8 + int(faces[2].height)};
    frame.fill(name, logical[slot_colours[i]]);
    cockpit_label(frame, faces[2], names[i + 1], name, 2);
    if(indicator_colours[i] >= 0) {
      frame.fill(layout.rect(1532 + i * 16), uint8_t(indicator_colours[i]));
    }
  }
}
void heads_down_display::draw(framebuffer &frame, uint32_t now, std::optional<vec3<int32_t>> nav) {
  int target = world.combat().unit(player).target;
  subjects[4] = target >= 0 && world.combat().herc(target) ? target : -1;
  frame.clip({0, 0, 639, 479});
  if(page_ == 0) {
    map_page(frame, now, nav);
  } else {
    damage_page(frame);
  }
  for(int i{0}; i < 15; ++i) {
    if(i >= 8 && i < 13) {
      continue;
    }
    // Hidden magnifiers retain their previous pixels outside the page screen.
    if(page_ == 1 && i >= 13) {
      continue;
    }
    int image = i < 2 ? 25 + int(i == page_)
                : i < 6 ? layout.words[1580 / 4] * 8 + 5 + (i - 2) * 2
                : i < 8 ? 21 + (i - 6) * 2
                        : 0;
    bool pushed = i >= 2 && (pressed == i || flash_painted[i]);
    if(pushed) {
      ++image;
    }
    auto r = buttons[i];
    frame.image(plates.at(image), r.left, r.top, true);
    if(i < 2) {
      cockpit_label(frame, faces[i == page_ ? 12 : 10], i ? "F8" : "F7", r, 2);
    } else if(i >= 13) {
      cockpit_label(frame, faces[pushed ? 5 : 4], text(9, i - 13), {r.left, r.top - 1, r.left + 54, r.top + 19},
                    2);
    }
  }
  frame.fill(layout.rect(1276), logical[subject_ == 0 ? 15 : 13]);
  frame.fill(buttons[9], logical[19]);
  cockpit_label(frame, faces[10], page_ == 0 ? "MAP" : text(12, category_), buttons[9], 2);
  comm_boxes(frame);
  for(size_t i{0}; i < flash_active.size(); ++i) {
    if(flash_active[i]) {
      flash_painted[i] = now < flash_deadlines[i];
      if(!flash_painted[i]) {
        flash_active[i] = false;
      }
    }
  }
}
} // namespace earthsiege2

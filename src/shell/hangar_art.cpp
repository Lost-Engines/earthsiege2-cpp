#include "hangar_art.h"
#include <algorithm>
#include <stdexcept>
namespace earthsiege2 {
namespace {
std::array<char const *, 9> constexpr layouts{"outl", "rapt", "toma", "sams", "colo",
                                              "apoc", "ogre", "mavr", "razr"};
std::array<char const *, 9> constexpr stems{"out", "rap", "tom", "sam", "col", "apoc", "ogr", "mav", "fly"};
auto read_part(binary_reader &f, bool arming, bool inset = false)->shell_part {
  shell_part p;
  p.id = f.integer<int16_t>();
  p.x = f.integer<int32_t>() + int(inset);
  p.y = f.integer<int32_t>() + int(inset);
  if(arming) {
    p.outline_x = f.integer<int32_t>() + int(inset);
    p.outline_y = f.integer<int32_t>() + int(inset);
  }
  p.frame = f.integer<int16_t>();
  p.flags = f.integer<int16_t>();
  if(p.id < 0 || p.id >= 30 || (p.flags & ~3)) {
    f.fail("invalid shell part");
  }
  return p;
}
auto read_layout(bytes source, bool arming)->shell_layout {
  binary_reader f{source, "shell picture layout"};
  shell_layout out;
  int count = arming ? 2 : f.integer<uint16_t>();
  for(int i{0}; i < count; ++i) {
    out.body.push_back(read_part(f, arming));
  }
  if(!arming) {
    out.internals = read_part(f, false);
  }
  count = f.integer<uint16_t>();
  for(int i{0}; i < count; ++i) {
    auto id = f.integer<int16_t>();
    auto n = f.integer<uint16_t>();
    for(int j{0}; j < n; ++j) {
      out.weapons[id].push_back(read_part(f, arming, arming));
    }
  }
  f.require_end();
  return out;
}
auto read_hotspots(bytes source)->std::array<std::vector<rectangle>, 9> {
  binary_reader f{source, "shell hotspots"};
  std::array<std::vector<rectangle>, 9> out;
  if(f.integer<uint16_t>() != 9) {
    f.fail("expected nine chassis");
  }
  for(int i{0}; i < 9; ++i) {
    auto id = f.integer<uint16_t>();
    auto count = f.integer<uint16_t>();
    if(id >= 9) {
      f.fail("invalid chassis");
    }
    for(int j{0}; j < count; ++j) {
      out[id].push_back(
          {f.integer<int32_t>(), f.integer<int32_t>(), f.integer<int32_t>(), f.integer<int32_t>()});
    }
  }
  f.require_end();
  return out;
}
} // anonymous namespace
auto condition_level(int value)->int {
  int constexpr floors[]{90, 80, 60, 30, 1};
  for(int i{0}; i < 5; ++i) {
    if(value >= floors[i]) {
      return i;
    }
  }
  return 5;
}
auto condition_colour(int value)->uint8_t {
  uint8_t constexpr colours[]{14, 13, 12, 11, 10, 39};
  return colours[condition_level(value)];
}
auto shell_layout::socket(int weapon, int part) const->shell_part const * {
  auto i = weapons.find(weapon);
  if(i != weapons.end()) {
    for(auto const &p : i->second) {
      if(p.id == part) {
        return &p;
      }
    }
  }
  return nullptr;
}
hangar_art::hangar_art(resource_store const &r) : resources{r} {
  for(int i{0}; i < 9; ++i) {
    arming[i] = read_layout(r.read("gam/arm_" + std::string(layouts[i]) + ".dat", program::shell), true);
    repair[i] = read_layout(r.read("gam/rpr_" + std::string(layouts[i]) + ".dat", program::shell), false);
  }
  arm_hotspots = read_hotspots(r.read("gam/arm_hots.dat", program::shell));
  repair_hotspots = read_hotspots(r.read("gam/rpr_hots.dat", program::shell));
  binary_reader f{r.read("gam/arm_weap.dat", program::shell), "weapon pictures"};
  for(auto *list : {&weapons, &guidance}) {
    auto count = f.integer<uint16_t>();
    for(int i{0}; i < count; ++i) {
      weapon_picture p;
      p.id = f.integer<int16_t>();
      p.x = f.integer<int32_t>();
      p.y = f.integer<int32_t>();
      p.frame = f.integer<int16_t>();
      list->push_back(p);
    }
  }
  f.require_end();
}
auto hangar_art::bank(std::string const &name)->std::vector<bitmap> const & {
  auto it = banks.find(name);
  if(it == banks.end()) {
    it = banks.emplace(name, read_bitmaps(resources.read("dba/" + name + ".dba", program::shell))).first;
  }
  return it->second;
}
void hangar_art::part(framebuffer &frame, rectangle box, shell_part const &p, std::string const &name,
                      std::span<std::pair<uint8_t, uint8_t> const> remaps) {
  if(p.frame < 0) {
    return;
  }
  auto const &frames{bank(name)};
  // Some construction banks have no partial-build frame. Do not read outside them.
  if(size_t(p.frame) >= frames.size()) {
    return;
  }
  auto const &b{frames[p.frame]};
  clip_scope clip{frame, box};
  int x = box.left + p.x;
  int y = box.top + p.y;
  if(!(p.flags & 1)) {
    frame.image(b, x, y, true, p.flags & 2);
  } else {
    for(unsigned yy{0}; yy < b.height; ++yy) {
      for(unsigned xx{0}; xx < b.width; ++xx) {
        auto ink = b.pixels[size_t(yy) * b.width + xx];
        if(ink) {
          frame.pixel(x + ((p.flags & 2) ? b.width - 1 - xx : xx), y + b.height - 1 - yy, ink);
        }
      }
    }
  }
  auto c = frame.clip();
  auto pixels = frame.pixels();
  for(auto [from, to] : remaps) {
    if(to != 16) {
      for(int yy = std::max(y, c.top); yy <= std::min(y + int(b.height), c.bottom); ++yy) {
        for(int xx = std::max(x, c.left); xx <= std::min(x + int(b.width), c.right); ++xx) {
          auto &v{pixels[size_t(yy) * frame.width() + xx]};
          if(v == from) {
            v = to;
          }
        }
      }
    }
  }
}
void hangar_art::bay(framebuffer &frame, shell_painter &ui, hangar_machine const *h, int selected) {
  rectangle box{5, 43, 235, h ? 303 : 304};
  ui.panel(box, 0x22);
  if(!h) {
    part(frame, box, {
      .frame = 0,
      .x = 1,
      .y = 1
    }, "mt_3qtr");
    part(frame, box, {
      .frame = 1,
      .x = 1,
      .y = 140
    }, "mt_3qtr");
    return;
  }
  auto const &layout{arming.at(h->type)};
  std::string stem = stems.at(h->type);
  struct entry {
    shell_part p;
    std::string name;
  };
  std::map<int, entry> parts;
  for(size_t i{0}; i < layout.body.size(); ++i) {
    auto p = layout.body[i];
    std::string name = stem + "_bod";
    if(h->progress < 100) {
      if(!h->progress) {
        name = "mt_3qtr";
        p.frame = i;
      } else {
        p.frame = (h->progress < 51 ? 2 : 4) + i;
      }
    }
    parts[p.id] = {p, std::move(name)};
  }
  for(size_t i{0}; i < h->mounts.size(); ++i) {
    if(h->mounts[i]) {
      if(auto p = layout.socket(h->mounts[i]->weapon, i + 2)) {
        parts[p->id] = {*p, stem + "_wep"};
      }
    }
  }
  for(auto const &[id, p] : parts) {
    part(frame, box, p.p, p.name);
  }
  if(selected >= 0 && size_t(selected) < h->mounts.size()) {
    int id = h->mounts[selected] ? h->mounts[selected]->weapon : 0;
    if(auto p = layout.socket(id, selected + 2)) {
      auto outline = *p;
      outline.x = p->outline_x;
      outline.y = p->outline_y;
      std::array remaps{std::pair<uint8_t, uint8_t>{0xba, 99}};
      part(frame, box, outline, stem + "_out", remaps);
    }
  }
}
auto hangar_art::diagram(framebuffer &frame, shell_painter &ui, hangar_machine const *h, bool internals)
->std::vector<std::pair<int, rectangle>> {
  if(!h) {
    bay(frame, ui, nullptr);
    return {};
  }
  rectangle box{16, 47, internals ? 224 : 223, internals ? 303 : 302};
  ui.panel(box, 0x22);
  for(int x = box.left + 16; x < box.right; x += 16) {
    frame.fill({x, box.top, x, box.bottom}, 0x22);
  }
  for(int y = box.top + 16; y < box.bottom; y += 16) {
    frame.fill({box.left, y, box.right, y}, 0x22);
  }
  auto const &layout{repair.at(h->type)};
  std::string stem = layouts.at(h->type);
  if(internals) {
    uint8_t constexpr indices[]{0x1d, 0x1c, 0x18, 0x19, 0x17, 0x1e, 0x16, 0x1f, 0x1b};
    std::array<std::pair<uint8_t, uint8_t>, 9> remaps;
    for(int i{0}; i < 9; ++i) {
      remaps[i] = {indices[i], condition_colour(h->condition[13 + i])};
    }
    part(frame, box, *layout.internals, stem + "_int", remaps);
    if(h->type == 8) {
      part(frame, box, {
        .frame = 1,
        .x = 29,
        .y = 14
      }, stem + "_int");
    }
    return {};
  }
  struct entry {
    shell_part p;
    std::string name;
    uint8_t from;
    uint8_t to;
  };
  std::map<int, entry> parts;
  std::vector<std::pair<int, rectangle>> hotspots;
  for(size_t i{0}; i < repair_hotspots.at(h->type).size(); ++i) {
    hotspots.emplace_back(i, inside(box, repair_hotspots[h->type][i]));
  }
  for(auto const &p : layout.body) {
    parts[p.id] = {p, "rpr_" + stem, 14,
                   condition_colour(external_condition(*h, p.id >= 16 ? p.id - 16 : p.id))};
  }
  for(size_t i{0}; i < h->mounts.size(); ++i) {
    if(h->mounts[i]) {
      if(auto p = layout.socket(h->mounts[i]->weapon, i + 6)) {
        parts[p->id] = {*p, "rpr_wpns", 15, condition_colour(h->condition[23 + i])};
        if(p->frame >= 0 && size_t(p->frame) < bank("rpr_wpns").size()) {
          auto const &b{bank("rpr_wpns")[p->frame]};
          hotspots.emplace_back(i + 6, inside(box, {p->x, p->y, p->x + int(b.width), p->y + int(b.height)}));
        }
      }
    }
  }
  for(auto const &[id, p] : parts) {
    std::array remap{std::pair<uint8_t, uint8_t>{p.from, p.to}};
    part(frame, box, p.p, p.name, remap);
  }
  return hotspots;
}
void hangar_art::blueprint(framebuffer &frame, shell_painter &ui, rectangle box, int type) {
  ui.panel(box, 0x27);
  clip_scope clip{frame, box};
  for(int x = box.left + 16; x < box.right; x += 16) {
    frame.fill({x, box.top, x, box.bottom}, 0x18);
  }
  for(int y = box.top + 16; y < box.bottom; y += 16) {
    frame.fill({box.left, y, box.right, y}, 0x18);
  }
  auto body = repair.at(type).body;
  std::sort(body.begin(), body.end(), [](auto const &a, auto const &b){return a.id < b.id;});
  for(auto const &p : body) {
    part(frame, box, p, "rpr_" + std::string(layouts.at(type)));
  }
}
void hangar_art::weapon(framebuffer &frame, rectangle box, int id, int kind) {
  auto const &list{kind < 0 ? weapons : guidance};
  for(auto const &p : list) {
    if(p.id == (kind < 0 ? id : kind)) {
      part(frame, box, {
        .frame = p.frame,
        .x = p.x,
        .y = p.y
      }, "arm_weap");
      break;
    }
  }
}
} // namespace earthsiege2

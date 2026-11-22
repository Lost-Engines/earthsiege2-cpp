#include "damage_detail.h"
#include <algorithm>
#include "render/cockpit_instruments.h"
#include "render/mfd_status.h"
namespace earthsiege2 {
namespace {
std::array<int, 3> constexpr slot_colours{12, 15, 26};
auto moved(rectangle r, vec2<int32_t> p)->rectangle {
  return {r.left + p[0], r.top + p[1], r.right + p[0], r.bottom + p[1]};
}
} // anonymous namespace
damage_detail::damage_detail(resource_store const &r)
    : resources{r},
      strings{read_string_groups(r.read("str/strings0.str"))},
      weapon_icons{read_bitmaps(r.read("hba/weapons.hba"))} {
  static std::array constexpr names{"cpblue", "cpgreen", "cpred", "cpylw", "cpon", "cppress", "cpoff",
                                    "cpgrey", "cpblack", "cporange", "white", "gray", "dark"};
  for(size_t i{0}; i < faces.size(); ++i) {
    faces[i] = read_font(r.read("hfn/" + std::string(names[i]) + ".hfn"));
  }
  binary_reader colours{r.read("dat/colors.dat")};
  for(auto &c : logical) {
    c = uint8_t(colours.integer<int16_t>());
  }
  binary_reader sizes{r.read("pdg/weapons.pdg")};
  int count = sizes.integer<int32_t>();
  for(int i{0}; i < count; ++i) {
    weapon_sizes.push_back({sizes.integer<int32_t>() * 2, sizes.integer<int32_t>() * 2});
  }
  sizes.require_end();
}
auto damage_detail::text(int group, int item) const->std::string const & {
  return strings.at(group).at(item).text;
}
auto damage_detail::diagram(std::string const &stem)->diagram_asset const & {
  auto at = diagrams.find(stem);
  if(at == diagrams.end()) {
    at = diagrams
             .emplace(stem, diagram_asset{read_paper_doll(resources.read("pdg/" + stem + ".pdg")),
                                          read_bitmaps(resources.read("hba/" + stem + ".hba"))})
             .first;
  }
  return at->second;
}
void damage_detail::draw(framebuffer &frame, rectangle screen, rectangle damage_column, int category_,
                         damage_detail_subject const *subject, int subject_, std::string const &caption_text,
                         bool target_selected) {
  frame.fill(screen, logical[19]);
  auto caption_ink{[&](font const &face, std::string_view text, rectangle r, int alignment){
    // TextLabel_SetBounds receives the original offset (0, -1).
    --r.top;
    --r.bottom;
    cockpit_label(frame, face, text, r, alignment);
  }};
  auto caption{[&]{
    rectangle r{screen.left + 56, screen.bottom - 18, screen.left + 136, screen.bottom - 4};
    frame.fill(r, logical[subject_ == 0 ? 6 : subject_ == 4 ? 15 : slot_colours[subject_ - 1]]);
    caption_ink(faces[subject_ ? 2 : 3], caption_text, r, 2);
  }};
  caption();
  if(!subject) {
    int cx = (screen.left + screen.right) / 2;
    int cy = (screen.top + screen.bottom) / 2;
    rectangle r{cx - 40, cy, cx + 120, cy + 20};
    frame.fill(r, logical[15]);
    caption_ink(faces[2], text(19, target_selected), r, 2);
    return;
  }
  auto const &h{*subject};
  auto const &art{diagram(h.stem)};
  auto const &v{art.layout.views.at(category_ == 1 ? 1 : 0)};
  auto const &image{art.images.at(category_ == 1 ? 1 : 0)};
  vec2<int32_t> origin{screen.left + v.origin[0] * 2, screen.top + v.origin[1] * 2};
  frame.image(image, origin[0], origin[1], true);
  auto readings = h.readings;
  auto region{[&](diagram_region const &r){
    return rectangle{origin[0] + r.left * 2, origin[1] + r.top * 2, origin[0] + r.right * 2 + 1,
                     origin[1] + r.bottom * 2 + 1};
  }};
  if(category_ == 2) {
    recolour_diagram(frame, {origin[0], origin[1], origin[0] + v.size[0] * 2, origin[1] + v.size[1] * 2},
                     logical[12], logical[6], 3, logical[19]);
    for(auto const &r : v.regions) {
      if(r.colour != 12) {
        recolour_diagram(frame, region(r), logical[r.colour], logical[6], 3, logical[19]);
      }
    }
  }
  struct weapon_image {
    int mount{-1};
    int image{-1};
    rectangle area;
    vec2<int32_t> position;
    bool flip{false};
  };
  std::vector<weapon_image> weapons;
  for(size_t i{0}; i < art.layout.mounts.size(); ++i) {
    auto const &p{art.layout.mounts[i]};
    auto m = std::ranges::find(h.mounts, uint8_t(i), &damage_detail_weapon::slot);
    weapon_image w;
    if(m != h.mounts.end()) {
      w.mount = int(m - h.mounts.begin());
      int icon = m->icon;
      if(icon >= 0) {
        w.image = icon + p.frame_offset;
        auto size = weapon_sizes.at(w.image);
        int x = p.x * 2;
        int y = p.y * 2;
        if((p.alignment & 7) == 2) {
          x -= size[0];
        } else if((p.alignment & 7) == 4) {
          x -= size[0] / 2;
        }
        if((p.alignment & ~7) == 16) {
          y -= size[1];
        } else if((p.alignment & ~7) == 32) {
          y -= size[1] / 2;
        }
        w.area = moved({x, y, x + size[0], y + size[1]}, origin);
        w.flip = p.flags == 2;
        if(w.flip) {
          x -= int(weapon_icons.at(w.image).width) - size[0];
        }
        w.position = {origin[0] + x, origin[1] + y};
        frame.image(weapon_icons.at(w.image), w.position[0], w.position[1], true, w.flip);
        if(category_ != 2) {
          recolour_diagram(frame, w.area, logical[12], logical[6], 1, logical[19]);
        }
      }
    }
    weapons.push_back(w);
  }
  auto label{[&](int row, int damage, std::string const &name){
    if(row >= 13) {
      return;
    }
    int y = damage_column.top + row * 14;
    int divide = damage_column.right - faces[1].text_width("100");
    int face = std::array{1, 3, 9, 2, 7}[diagram_condition(damage)];
    caption_ink(faces[face], name, {damage_column.left + 60, y, divide, y + 8}, 1);
    caption_ink(faces[face], std::to_string((256 - damage) * 100 >> 8),
                {divide, y, damage_column.right, y + 8}, 1);
  }};
  if(category_ == 2) {
    for(size_t i{0}; i < weapons.size(); ++i) {
      auto const &w{weapons[i]};
      int damage = readings.at(32 + i);
      if(w.mount >= 0 && !h.mounts[w.mount].name.empty()) {
        label(int(i), damage, h.mounts[w.mount].name);
      }
      if(w.image >= 0) {
        auto colour = diagram_tint(damage, 0, logical[12], logical);
        recolour_diagram(frame, w.area, logical[12], colour, 0, logical[19]);
      }
    }
  } else {
    bool flyer = h.flyer;
    for(size_t i{0}; i < v.regions.size(); ++i) {
      auto const &r{v.regions[i]};
      int damage = readings.at((category_ == 0 ? 1 : 20) + r.index);
      label(int(i), damage, text((category_ == 0 ? 13 : 15) + flyer, r.index));
      if(category_ == 0 && !flyer && i == 1) {
        continue;
      }
      if(category_ == 0 && !flyer && i == 0) {
        damage = (int(readings[1]) + readings[2]) / 2;
      }
      auto tint = diagram_tint(damage, r.mode, logical[r.colour], logical);
      auto area = region(r);
      // Native mode 0 reads the clean art, so intact regions restore green over weapon blue.
      if(r.mode == 0) {
        for(int y = std::max(area.top, 0); y <= std::min(area.bottom, 479); ++y) {
          for(int x = std::max(area.left, 0); x <= std::min(area.right, 639); ++x) {
            int sx = x - origin[0];
            int sy = y - origin[1];
            if(sx >= 0 && sy >= 0 && sx < int(image.width) && sy < int(image.height) &&
               image.pixels[size_t(sy) * image.width + sx] == logical[r.colour]) {
              frame.pixel(x, y, uint8_t(tint));
            }
          }
        }
      } else {
        recolour_diagram(frame, area, logical[r.colour], tint, r.mode, logical[19]);
      }
    }
  }
}
} // namespace earthsiege2

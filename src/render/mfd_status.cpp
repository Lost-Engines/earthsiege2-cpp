#include "mfd_status.h"
#include <algorithm>
#include <stdexcept>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto diagram_condition(int damage)->int {
  int intact = (256 - damage) * 100 >> 8;
  return intact >= 90 ? 0 : intact >= 74 ? 1 : intact >= 51 ? 2 : intact >= 1 ? 3 : 4;
}
auto status_region_damage(int id, bool flyer, std::span<int16_t const, 42> r)->int {
  switch(id) {
  case 0:
    return flyer ? r[1] : (int(r[1]) + r[2]) / 2;
  case 4:
    return r[5];
  case 5:
    return r[6];
  case 6:
    return r[7];
  case 7:
    return flyer ? r[8] : (int(r[8]) + r[10] + r[12]) / 3;
  case 8:
    return flyer ? r[9] : (int(r[9]) + r[11] + r[13]) / 3;
  case 13:
    if(!flyer) {
      return (int(r[14]) + r[16] + r[18]) / 3;
    }
    break;
  case 14:
    if(!flyer) {
      return (int(r[15]) + r[17] + r[19]) / 3;
    }
    break;
  }
  throw std::runtime_error{"unrecognised compact diagram region"};
}
auto diagram_tint(int damage, int mode, int key, std::span<uint8_t const, 27> colours)->int {
  int condition = diagram_condition(damage);
  if(mode == 1) {
    return condition < 3 ? key : colours[condition == 3 ? 6 : 17];
  }
  std::array constexpr ids{12, 15, 20, 9, 18};
  return colours[ids[condition]];
}
void recolour_diagram(framebuffer &frame, rectangle r, int key, int tint, int mode, int background) {
  if(r.top < 0 || (mode != 2 && key == tint)) {
    return;
  }
  auto clip = frame.clip();
  r.left = std::max(r.left, clip.left);
  r.right = std::min(r.right, clip.right);
  r.top = std::max(r.top, clip.top);
  r.bottom = std::min(r.bottom, clip.bottom);
  for(int y = r.top; y <= r.bottom; ++y) {
    for(int x = r.left; x <= r.right; ++x) {
      auto &pixel = frame.pixels()[size_t(y) * frame.width() + x];
      if(mode == 2) {
        if(pixel != background) {
          pixel = uint8_t(pixel + tint);
        }
      } else if(pixel == key) {
        pixel = uint8_t(tint);
      }
    }
  }
}
void paint_status(status_page &page, status_subject const &s, status_art const &art,
                  vec3<int32_t> const &viewer, rectangle viewport, bool scrambled,
                  std::span<uint8_t const, 27> colours,
                  std::vector<std::vector<attributed_string>> const &strings) {
  auto text = [&](int group, int entry = 0)->std::string const & {
    return strings.at(group).at(entry).text;
  };
  auto label = [&](int i, std::string value){ page.labels[i].text = std::move(value); };
  page.drawing.clear();
  auto fill = viewport;
  fill.top += 2;
  fill.right -= 2;
  fill.bottom -= 2;
  page.drawing.push_back({0, fill, 0, 0, 0, 17, 0});
  if(!s.present) {
    page.labels[1].face = status_font::blue;
    label(0, text(20, 1));
    label(1, text(26));
    for(int i = 2; i < 5; ++i) {
      label(i, {});
    }
    return;
  }
  int condition = diagram_condition(s.damage);
  if(s.kind == 0) {
    if(!art.diagram) {
      throw std::runtime_error{"missing HERC diagram"};
    }
    auto const &v = *art.diagram;
    int x = viewport.left + v.origin[0] * 2 + 17, y = viewport.top + v.origin[1] * 2 + 2;
    if(!scrambled) {
      page.drawing.push_back({1, {x, y, x, y}, 0, 2});
    }
    for(auto const &r : v.regions) {
      int damage = status_region_damage(r.index, s.flyer, s.readouts);
      int key = colours[r.colour];
      page.drawing.push_back({2,
                              {x + r.left * 2, y + r.top * 2, x + r.right * 2 + 1, y + r.bottom * 2 + 1},
                              0,
                              0,
                              key,
                              diagram_tint(damage, r.mode, key, colours),
                              r.mode});
    }
    if(!scrambled && s.side == 1 && s.target_component) {
      int component = *s.target_component;
      switch(component) {
      case 1:
        component = 0;
        break;
      case 9:
      case 11:
        component = 7;
        break;
      case 10:
      case 12:
        component = 8;
        break;
      case 15:
      case 16:
      case 17:
      case 18:
        component = 13;
        break;
      }
      for(auto const &r : v.regions) {
        if(r.index == component) {
          page.drawing.push_back(
              {3,
               {x + r.left * 2 - 1, y + r.top * 2 - 1, x + r.right * 2 + 2, y + r.bottom * 2 + 2},
               0,
               0,
               0,
               colours[16],
               4});
          break;
        }
      }
    }
    label(0, text(20, s.own || s.squadmate ? 0 : 1));
    page.labels[1].face = s.side == 0 ? status_font::green : status_font::red;
    label(1, scrambled ? "XXXXXXXXX" : s.own ? text(17) : s.name);
    condition = 0;
    if(s.destroyed) {
      condition = 4;
    } else {
      auto [low, high] = std::minmax_element(s.readouts.begin() + 20, s.readouts.begin() + 32);
      condition = *low > 128 ? 3 : *high > 0 ? 2 : 0;
    }
    if(!condition && s.shields_down) {
      condition = 1;
    }
  } else if(s.kind == 1 || s.kind == 2 || s.kind == 3) {
    int bank = s.kind == 2 ? 3 : s.kind == 3 ? 2 : 1;
    int x = viewport.left + ((viewport.right - viewport.left - art.silhouette_size[0]) >> 1);
    int y = viewport.top + ((viewport.bottom - viewport.top - art.silhouette_size[1]) >> 1);
    page.drawing.push_back({1, {x, y, x, y}, bank, s.kind == 2 ? 0 : s.silhouette});
    label(0, text(20, 1));
    label(1, scrambled ? "XXXXXXXXX" : s.kind == 2 ? s.name : text(s.kind == 3 ? 24 : 23, s.silhouette));
  } else {
    page.labels[1].face = status_font::blue;
    label(0, text(20, 1));
    label(1, scrambled ? "XXXXXXXXX" : text(27));
  }
  if(s.kind >= 0 && s.kind <= 3) {
    label(2, text(21));
    label(3, scrambled ? "XXXXXX" : text(28, condition));
    if(s.side == 0) {
      label(4, scrambled ? "XXX" : "[ " + std::to_string((256 - s.damage) * 100 >> 8) + "% ]");
    }
  }
  if(s.side == 1) {
    vec3<int32_t> delta;
    for(size_t i = 0; i < 3; ++i) {
      delta[i] = wrap_long(int64_t(s.position[i]) - viewer[i]);
    }
    label(4, text(20, 2) + (scrambled ? "XXXXX" : std::to_string(fast_distance(delta) / 1000 * 6)));
  }
}
void status_latch::retain(int parked, bool neutralised, uint32_t now) {
  if(subject < 0 || parked >= 0) {
    subject = parked;
  } else if(neutralised) {
    if(!hold_armed) {
      hold_armed = true;
      hold_deadline = now + 300;
    } else if(now > hold_deadline) {
      hold_armed = false;
      subject = -1;
    }
  } else {
    subject = -1;
  }
}
void status_latch::update_scramble(uint32_t now) {
  if(scramble_requested) {
    scramble_requested = false;
    scrambled = true;
    scramble_deadline = now + 30;
  } else if(scrambled && now > scramble_deadline) {
    scrambled = false;
  }
}
} // namespace earthsiege2

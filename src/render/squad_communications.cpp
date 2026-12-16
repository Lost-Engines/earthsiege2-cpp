#include "squad_communications.h"
#include <algorithm>
#include <format>
#include "render/cockpit_instruments.h"
#include "render/ui_primitives.h"
namespace earthsiege2 {
namespace {
auto flatten(resource_store const &r, std::string const &path)->std::vector<attributed_string> {
  std::vector<attributed_string> out;
  for(auto const &group : read_string_groups(r.read(path))) {
    out.insert(out.end(), group.begin(), group.end());
  }
  return out;
}
auto slot_colour(int slot)->int {
  return std::array{12, 15, 26}.at(slot);
}
void border(framebuffer &f, rectangle r, uint8_t c) {
  f.fill({r.left, r.top, r.right, r.top}, c);
  f.fill({r.left, r.bottom, r.right, r.bottom}, c);
  f.fill({r.left, r.top, r.left, r.bottom}, c);
  f.fill({r.right, r.top, r.right, r.bottom}, c);
}
} // anonymous namespace
auto pilot_caption_plan(std::string_view caption, int slot, rectangle r, font const &face,
                        std::span<uint8_t const, 27> colours, int screen_width)
->std::vector<std::vector<int32_t>> {
  int width = face.text_width(caption);
  int x = (screen_width >> 1) - (width >> 1);
  r.left = x - 20;
  r.right = x + width + 20;
  int fill = colours[19];
  int edge = colours[9];
  if(slot >= 0) {
    fill = colours[slot_colour(slot)];
    edge = uint8_t(fill - 1);
  }
  return {{0, 0, fill, r.left, r.top, r.right, r.bottom},
          {0, 4, edge, r.left, r.top, r.right, r.bottom},
          {1, x, r.bottom - ((r.bottom - r.top - face.ink_height) >> 1)}};
}
squad_communications::squad_communications(resource_store const &r, mission_scene const &scene,
                                           std::span<squad_member const> squad, size_t player,
                                           int training_mission, random_state *presentation)
    : resources{r},
      red{read_font(r.read("hfn/cpred.hfn"))},
      dark{read_font(r.read("hfn/dark.hfn"))},
      white{read_font(r.read("hfn/white.hfn"))},
      training{training_mission},
      random{presentation ? *presentation : owned_random} {
  auto names = flatten(r, "str/pilots.str");
  binary_reader data{r.read("dat/colors.dat")};
  for(auto &c : colours) {
    c = uint8_t(data.integer<int16_t>());
  }
  for(auto image : read_bitmaps(r.read("dba/static.dba"))) {
    static_images.push_back(std::move(image));
  }
  catalogs[-1] = flatten(r, std::format("str/command{}.str", training));
  headquarters = read_string_groups(r.read("str/strings0.str")).at(8).at(0).text;
  for(int bank : {1, 2, 4}) {
    catalogs[bank] = flatten(r, std::format("str/pilot{}.str", bank));
  }
  int slot{0};
  for(auto id : scene.groups.at(scene.actors.at(player).group).actors) {
    if(id == player) {
      continue;
    }
    if(slot == 3) {
      break;
    }
    auto const &actor{scene.actors.at(id)};
    if(actor.roster < 0 || size_t(actor.roster) >= squad.size()) {
      continue;
    }
    auto &s{seats[slot]};
    s.actor = int(id);
    s.pilot = squad[actor.roster].pilot;
    if(s.pilot < 0 || size_t(s.pilot) >= names.size()) {
      continue;
    }
    auto portrait = s.pilot / 3;
    s.bank = (portrait >> 2) + 1;
    if(s.bank == 3) {
      s.bank = 4;
    }
    s.name = names[s.pilot].text;
    for(auto image : read_bitmaps(r.read(std::format("dba/pilot{}.dba", portrait)))) {
      s.portraits.push_back(std::move(image));
    }
    binary_reader offsets{r.read(std::format("ofs/pilot{}.ofs", portrait))};
    for(int i{0}; i < 27; ++i) {
      offsets.integer<int32_t>();
      s.offsets[i] = {offsets.integer<int32_t>(), offsets.integer<int32_t>()};
    }
    offsets.require_end();
    radio.boxes[slot++].occupied = true;
  }
  port.begin = [this](auto const &m){begin(m);};
  port.show = [this](auto const &m){return show(m);};
  port.erase = [this]{return erase();};
}
void squad_communications::post(int id, int actor, uint32_t now) {
  int slot{-1};
  if(actor >= 0 && !training) {
    for(int i{0}; i < 3; ++i) {
      if(seats[i].actor == actor && radio.boxes[i].occupied) {
        slot = i;
      }
    }
    if(slot < 0) {
      return;
    }
  }
  auto const &catalog{catalogs.at(slot < 0 ? -1 : seats[slot].bank)};
  auto at = std::ranges::find_if(
      catalog, [&](auto const &s){return !s.attributes.empty() && s.attributes[0] == id;});
  if(at == catalog.end()) {
    return;
  }
  int count = int(std::ranges::count_if(
      catalog, [&](auto const &s){return !s.attributes.empty() && s.attributes[0] == id;}));
  // Retail's StepToVariant starts from the first entry each time. A nonzero
  // roll therefore chooses the second recording, even for three-way replies.
  if(!training && count > 1 && uint16_t(random.next()) % count) {
    ++at;
  }
  port.post(slot, at->text, at->attributes, now);
}
void squad_communications::handle(combat_event const &e, uint32_t now) {
  if(e.kind == combat_event_kind::squad_message || e.kind == combat_event_kind::squad_reply) {
    post(e.value, e.actor, now);
  } else if(e.kind == combat_event_kind::message && e.actor < 0 && e.other == 1) {
    post(e.value, -1, now);
  }
}
void squad_communications::begin(queued_message const &m) {
  if(m.subject < 0) {
    return;
  }
  int slot = m.subject;
  auto &s{seats.at(slot)};
  auto &b{radio.boxes.at(slot)};
  auto voice = std::format("simvoice/p{}_{:02}{:03}.wav", s.bank, m.id, m.variant);
  if(!resources.find(voice)) {
    port.ready = true;
    port.cancelled = true;
    return;
  }
  s.voice = voice;
  s.script.clear();
  auto path = std::format("snc/p{}_{:02}{:03}.snc", char('a' + s.pilot / 3), m.id, m.variant);
  if(resources.find(path)) {
    auto data = resources.read(path);
    s.script.assign(data.begin(), data.end());
  }
  b.message = m.id;
  b.phase = 1;
  b.deadline = now_ + 20;
  if(!static_playing()) {
    hiss();
  }
  service_radio(radio, now_, *this);
  if(radio.speaker < 0) {
    radio.speaker = slot;
    picture = {};
  }
  b.token = int32_t(m.token);
}
auto squad_communications::show(queued_message const &m)->bool {
  if(disabled || transition) {
    return false;
  }
  if(training) {
    port.shown = true;
    port.suppressed = mode == 1;
    if(mode != 1) {
      auto const &catalog{catalogs.at(-1)};
      std::vector<std::string> sentences;
      auto at = std::ranges::find_if(
          catalog, [&](auto const &s){return !s.attributes.empty() && s.attributes[0] == m.id;});
      int count = int(std::ranges::count_if(
          catalog, [&](auto const &s){return !s.attributes.empty() && s.attributes[0] == m.id;}));
      for(int i{0}; i < count && at != catalog.end(); ++i, ++at) {
        sentences.push_back(at->text);
      }
      instruction = wrap_training_text(sentences);
    }
    if(mode != 0 && speak) {
      speak(std::format("simvoice/tm{}_{:04}.wav", training, m.id + 1));
    }
    return true;
  }
  if(mode == 1) {
    return true;
  }
  caption = (m.subject < 0 ? headquarters : seats.at(m.subject).name) + ": " + m.text.substr(0, 74);
  caption_slot = m.subject;
  port.shown = true;
  return true;
}
auto squad_communications::erase()->bool {
  if(transition) {
    return false;
  }
  port.shown = false;
  caption.clear();
  return true;
}
void squad_communications::service_speech() {
  for(auto &s : seats) {
    s.speech.service(now_);
  }
}
auto squad_communications::start_speech(int slot)->bool {
  auto &s{seats.at(slot)};
  s.speech.start(s.script, now_);
  if(mode != 0 && speak && s.speech.frame != 0) {
    speak(s.voice);
  }
  return true;
}
auto squad_communications::speech_frame(int slot)->int {
  return seats.at(slot).speech.frame;
}
void squad_communications::ready(int token) {
  if(port.current() && uint32_t(token) == port.current()->token && port.due) {
    port.ready = true;
  }
}
void squad_communications::cancel(int token) {
  if((port.current() && uint32_t(token) == port.current()->token) || token == 0) {
    port.cancelled = true;
  }
}
auto squad_communications::static_playing()->bool {
  return hiss_playing && hiss_playing();
}
void squad_communications::hiss() {
  if(tone) {
    tone(28);
  }
}
void squad_communications::idle(int slot) {
  if(radio.boxes.at(slot).destroyed) {
    static_frame(slot);
  } else {
    seats.at(slot).picture = {};
  }
}
auto squad_communications::flush(int)->bool {
  return heads_down;
}
void squad_communications::publish(int slot, bitmap const &image, vec2<int32_t> offset) {
  seats.at(slot).picture = {&image, offset, slot, radio.boxes[slot].phase};
  if(radio.speaker == slot) {
    picture = seats.at(slot).picture;
  }
}
void squad_communications::static_frame(int slot) {
  auto &s{seats.at(slot)};
  publish(slot, static_images.at(s.static_cursor));
  s.static_cursor = (s.static_cursor + 1) % 5;
}
void squad_communications::portrait(int slot, int frame) {
  random.next();
  auto const &s{seats.at(slot)};
  if(frame >= 0 && size_t(frame) < s.portraits.size()) {
    publish(slot, s.portraits[frame], s.offsets.at(frame));
  }
}
void squad_communications::scream(int slot) {
  auto &s{seats.at(slot)};
  auto &b{radio.boxes.at(slot)};
  if(s.scream_static) {
    static_frame(slot);
  } else {
    portrait(slot, 27);
  }
  if(now_ > b.deadline) {
    s.scream_static = !s.scream_static;
  }
  if(s.scream_static != s.previous_scream) {
    b.deadline = now_ + std::max<int>(5, random.bounded(20));
  }
  s.previous_scream = s.scream_static;
}
void squad_communications::update(uint32_t now, mission_combat const &combat) {
  // The MFD consumes the published frame before the HDD services its comm boxes.
  mfd_picture = radio.speaker < 0 || picture.slot != radio.speaker ? radio_picture{} : picture;
  now_ = now;
  for(int i{0}; i < 3; ++i) {
    if(radio.boxes[i].occupied) {
      radio.boxes[i].destroyed = combat.unit(seats[i].actor).destroyed;
      if(radio.boxes[i].destroyed && radio.boxes[i].comms_out) {
        radio.boxes[i].phase = 1;
      }
    }
  }
  if(port.due && port.current() && (training || port.current()->clip)) {
    port.ready = true;
  }
  service_radio(radio, now, *this);
  port.tick(now, disabled);
}
auto squad_communications::transmission() const->radio_picture {
  return mfd_picture;
}
void squad_communications::draw_transmission(framebuffer &f, cockpit_layout const &layout) const {
  auto p = transmission();
  if(!p.image) {
    return;
  }
  auto r = layout.rect(952);
  r.left += 36;
  auto old = f.clip();
  f.clip({std::max(old.left, r.left), std::max(old.top, r.top), std::min(old.right, r.right),
          std::min(old.bottom, r.bottom)});
  f.fill(r, 17);
  draw_rotated_bitmap(f, *p.image, {r.left + 40 + p.offset[0], r.top + p.offset[1]}, 0,
                       {int(p.image->width) * 2, int(p.image->height) * 2});
  if(p.phase == 2) {
    rectangle label{r.left + 44, r.top + 92, r.left + 148, r.top + 104};
    f.fill(label, colours[slot_colour(p.slot)]);
    cockpit_label(f, dark, seats[p.slot].name, label, 2);
  }
  f.clip(old);
}
void squad_communications::draw_caption(framebuffer &f, cockpit_layout const &layout) const {
  if(!port.shown || transition || port.suppressed) {
    return;
  }
  if(training) {
    int width = instruction.widest < 0 ? 0 : white.text_width(instruction.lines.at(instruction.widest));
    int x = (f.width() >> 1) - (width >> 1);
    int top = layout.rect(1668).top - layout.words.at(1664 / 4) * 2;
    rectangle r{x - 20, top, x + width + 20, top + int(instruction.lines.size() + 1) * 16};
    f.fill(r, colours[19]);
    border(f, r, colours[9]);
    for(size_t i{0}; i < instruction.lines.size(); ++i) {
      f.text(white, instruction.lines[i], x, top + 24 + int(i) * 16);
    }
    return;
  }
  for(auto const &c : pilot_caption_plan(caption, caption_slot, layout.rect(1668), red, colours, f.width())) {
    if(c[0] == 1) {
      f.text(red, caption, c[1], c[2]);
    } else {
      rectangle r{c[3], c[4], c[5], c[6]};
      if(c[1] == 0) {
        f.fill(r, uint8_t(c[2]));
      } else {
        border(f, r, uint8_t(c[2]));
      }
    }
  }
}
} // namespace earthsiege2

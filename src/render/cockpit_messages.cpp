#include "cockpit_messages.h"
namespace earthsiege2 {
auto computer_message_plan(computer_messages const &c, rectangle r, font const &face,
                           std::span<uint8_t const, 27> colours, uint32_t now, bool transition)
->std::vector<std::vector<int32_t>> {
  // MessagePort_Erase fills the box after the world pass, for this frame only.
  if(c.erased) {
    return {{0, 0, colours[19], r.left, r.top, r.right, r.bottom}};
  }
  if(transition || !c.port.shown || c.port.suppressed) {
    return {};
  }
  std::vector<std::vector<int32_t>> plan{{0, 0, colours[19], r.left, r.top, r.right, r.bottom},
                                         {0, 4, colours[9], r.left, r.top, r.right, r.bottom}};
  if(!c.blink || (now & 32)) {
    auto message = c.port.current();
    int x = message && message->id == 54 ? r.left + ((r.right - r.left - face.text_width(c.text)) >> 1)
                                         : c.scroll_x;
    int baseline = r.top + ((r.bottom - r.top - int(face.height)) >> 1) + face.ink_height + 1;
    // Narrowing the native translated viewport also advances the glyph
    // origin by the six-pixel left inset.
    plan.push_back({1, x + 6, baseline, r.left + 6, r.top, r.right - 6, r.bottom});
  }
  return plan;
}
cockpit_messages::cockpit_messages(resource_store const &r) : red{read_font(r.read("hfn/cpred.hfn"))} {
  for(auto const &group : read_string_groups(r.read("str/system.str"))) {
    for(auto const &s : group) {
      if(!s.attributes.empty()) {
        catalog.try_emplace(s.attributes[0], s);
  }
    }
      }
  binary_reader data{r.read("dat/colors.dat")};
  for(auto &c : colours) {
    c = uint8_t(data.integer<int16_t>());
  }
}
void cockpit_messages::post(int id, uint32_t now) {
  auto at = catalog.find(id);
  if(at != catalog.end()) {
    computer.port.post(-1, at->second.text, at->second.attributes, now);
  }
}
void cockpit_messages::replace(int a, int b, int selected, uint32_t now) {
  computer.port.withdraw(a, -1);
  computer.port.withdraw(b, -1);
  post(selected, now);
}
void cockpit_messages::handle(combat_event const &e, uint32_t now) {
  if(e.kind == combat_event_kind::message && !(e.actor < 0 && e.other == 1)) {
    post(e.value, now);
  }
}
void cockpit_messages::draw(framebuffer &frame, cockpit_layout const &layout, uint32_t now, bool transition) const {
  auto old = frame.clip();
  for(auto const &c : computer_message_plan(computer, layout.rect(1684), red, colours, now, transition)) {
    if(c[0] == 0) {
      rectangle r{c[3], c[4], c[5], c[6]};
      auto colour = uint8_t(c[2]);
      if(c[1] == 0) {
        frame.fill(r, colour);
      } else {
        frame.fill({r.left, r.top, r.right, r.top}, colour);
        frame.fill({r.left, r.bottom, r.right, r.bottom}, colour);
        frame.fill({r.left, r.top, r.left, r.bottom}, colour);
        frame.fill({r.right, r.top, r.right, r.bottom}, colour);
      }
    } else {
      frame.clip({std::max(old.left, c[3]), std::max(old.top, c[4]), std::min(old.right, c[5]),
                  std::min(old.bottom, c[6])});
      frame.text(red, computer.text, c[1], c[2]);
      frame.clip(old);
    }
  }
}
} // namespace earthsiege2

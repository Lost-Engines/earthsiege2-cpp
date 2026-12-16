#include "panel_lifecycle.h"
#include <algorithm>
#include <stdexcept>
#include "simulation/fixed_math.h"
namespace earthsiege2 {
void panel_power::arm(uint32_t now) {
  armed = true;
  start = now;
}
auto panel_power::charge(uint32_t now, int value)->int {
  auto elapsed = now - start;
  if(elapsed > 50) {
    done = true;
  }
  return done ? value : std::min(wrap_long(int64_t(elapsed) * 25), value);
}
auto panel_power::shields(uint32_t now, std::array<int, 2> values)->std::array<int, 2> {
  if(done) {
    return values;
  }
  auto elapsed = wrap_long(now - start);
  std::array<int, 2> shown{std::min(elapsed, values[0]), std::min(elapsed, values[1])};
  done = shown == values;
  return shown;
}
auto panel_power::heading(uint32_t now, uint16_t value)->uint16_t {
  if(!armed || done) {
    return value;
  }
  auto ramp = uint16_t((now - start) * 50);
  if(value > 0x8000) {
    ramp = uint16_t(-ramp);
    if(value < ramp) {
      return ramp;
    }
  } else if(value > ramp) {
    return ramp;
  }
  done = true;
  return value;
}
cockpit_power::cockpit_power(bool flyer) {
  if(flyer) {
    complete = true;
    for(auto &r : rows) {
      r.armed = r.done = true;
    }
    shield.armed = shield.done = hud.armed = hud.done = mfd.armed = mfd.done = true;
  }
}
void cockpit_power::tick(uint32_t now, unsigned mask) {
  if(!start || complete) {
    return;
  }
  auto elapsed = now - start;
  for(unsigned i{0}; i < rows.size(); ++i) {
    if((mask & (1u << i)) && elapsed > 20 * (i + 1) && !rows[i].armed) {
      rows[i].arm(now);
    }
  }
  std::array other{&shield, &hud, &mfd};
  for(unsigned i{0}; i < other.size(); ++i) {
    if((mask & (1u << (i + 10))) && elapsed && !other[i]->armed) {
      other[i]->arm(now);
    }
  }
  if(elapsed > 200) {
    complete = true;
  }
}
auto panel_sequence::select(int index)->bool {
  // Retail accepts count itself and then reads outside its array. No valid
  // sequence occupies that slot; retain the current one for every invalid ID.
  if(index < 0 || size_t(index) >= sets.size()) {
    return false;
  }
  sequence = index;
  return true;
}
void panel_sequence::begin(uint32_t now) {
  auto const &frames{sets.at(sequence)};
  if(frames.size() < 2) {
    throw std::runtime_error{"panel sequence needs two frames"};
  }
  state = 1;
  cursor = 0;
  start = now;
  elapsed = frames[0].hold;
  deadline = start + elapsed;
  painted = frames[0].image;
}
auto panel_sequence::step(uint32_t now, bool repaint)->bool {
  painted = -1;
  if(state != 1) {
    if(state == 2) {
      state = 0;
    }
    return false;
  }
  auto const &frames{sets.at(sequence)};
  if(now > deadline) {
    do {
      ++cursor;
      if(size_t(cursor) >= frames.size() - 1) {
        state = 2;
        break;
      }
      elapsed += frames[cursor].hold;
    } while(now > start + elapsed);
    deadline = start + elapsed;
    repaint = true;
  }
  if(repaint) {
    painted = frames[cursor].image;
  }
  return true;
}
auto panel_sequence::image() const->int {
  return sets.at(sequence).at(cursor).image;
}
void panel_dropout::tick(int condition, uint32_t now, random_state &random, panel_sequence *s) {
  previous = dark;
  if(!condition) {
    dark = true;
    return;
  }
  if(!deadline) {
    auto low = ranges[dark ? 0 : 2];
    auto high = ranges[dark ? 1 : 3];
    deadline = now + (high == low ? low : uint16_t(random.next()) % (high - low) + low);
  } else if(now > deadline) {
    if(!s) {
      dark = !dark;
      deadline = 0;
    } else if(!s->state) {
      s->select(selectors[dark]);
      s->begin(now);
    } else if(!s->step(now)) {
      dark = !dark;
      deadline = 0;
    }
  }
}
auto weapon_dropout_sequence()->panel_sequence {
  panel_sequence s;
  s.sets.resize(2);
  for(int i{1}; i <= 9; ++i) {
    s.sets[0].push_back({i, 1});
    s.sets[1].push_back({10 - i, 1});
  }
  return s;
}
auto scanner_power_sequence()->panel_sequence {
  panel_sequence s;
  s.sets.resize(1);
  for(int i{0}; i < 10; ++i) {
    s.sets[0].push_back({i, 7});
  }
  return s;
}
auto mfd_dropout_sequences()->std::array<panel_sequence, 3> {
  std::array<panel_sequence, 3> out;
  out[0].sets = {{{0, 4}, {4, 4}, {0, 4}}};
  out[1].sets = {{{4, 4}, {0, 4}}};
  out[2].sets = {{{4, 4}, {5, 4}, {6, 4}}};
  return out;
}
auto hud_dropout_ranges(int condition)->std::array<int, 4> {
  static std::array<std::array<int, 4>, 5> constexpr ranges{
      {{0, 0, 0, 0}, {30, 120, 180, 900}, {60, 120, 180, 360}, {90, 160, 180, 360}, {120, 200, 120, 300}}};
  return ranges.at(condition);
}
auto mfd_dropout_ranges(int condition)->std::array<int, 4> {
  return condition == 1 ? std::array{30, 120, 180, 900} : std::array{60, 120, 180, 360};
}
cockpit_panels::cockpit_panels(bool flyer)
    : power_{flyer},
      mfd_wipes{mfd_dropout_sequences()},
      radar{scanner_power_sequence()} {
  for(auto &s : row_wipes) {
    s = weapon_dropout_sequence();
  }
  for(auto &d : row_faults) {
    d.ranges = {120, 360, 180, 1800};
  }
}
auto cockpit_panels::diagnostics() const->std::array<std::array<int32_t, 4>, 13> {
  std::array<std::array<int32_t, 4>, 13> result{};
  for(size_t i{0}; i < 10; ++i) {
    result[i] = {row_faults[i].dark, int32_t(row_faults[i].deadline), row_wipes[i].state, row_wipes[i].cursor};
  }
  auto const &wipe{mfd_wipes[mfd_set]};
  result[10] = {mfd_fault.dark, int32_t(mfd_fault.deadline), wipe.state, wipe.cursor};
  result[11] = {hdd_fault.dark, int32_t(hdd_fault.deadline), 0, 0};
  result[12] = {hud_fault.dark, int32_t(hud_fault.deadline), 0, 0};
  return result;
}
void cockpit_panels::update(uint32_t now, int view, bool transition, bool outside_entry, int mode, int sensor,
                            std::span<weapon_panel_input const, 10> weapons, std::array<int, 2> facings,
                            uint16_t real_heading, random_state &random) {
  unsigned mask = 7 << 10;
  for(unsigned i{0}; i < 10; ++i) {
    if(weapons[i].kind >= 0) {
      mask |= 1u << i;
    }
  }
  power_.tick(now, mask);
  // CockpitView_PerFrameUpdate services rows before shields, MFD and HDD.
  for(unsigned i{0}; i < 10; ++i) {
    auto &out{rows[i]};
    auto &p{power_.rows[i]};
    auto &d{row_faults[i]};
    auto &s{row_wipes[i]};
    auto const &in{weapons[i]};
    out.armed = p.armed;
    out.charge = in.charge;
    if(in.kind < 0 || !p.armed || (view != 0 && !transition)) {
      continue;
    }
    if(sensor) {
      d.tick(sensor, now, random, &s);
    }
    out.dark = d.dark || s.state;
    out.wipe = out.dark ? s.image() : -1;
    if(!out.dark && !p.done) {
      if(in.kind < 2) {
        out.charge = p.charge(now, in.charge);
      } else {
        p.done = true;
      }
    }
  }
  shield_armed = power_.shield.armed;
  shield_filling = shield_armed && !power_.shield.done;
  // The original shield gauge has an empty rect at canvas (0,0).
  // The inclusive visibility test still sees it at the edge of the left glance.
  if(view == 0 || view == 3) {
    shields = power_.shield.done ? facings
              : power_.shield.armed ? power_.shield.shields(now, facings)
                                    : std::array<int, 2>{};
  }
  scanner_frame = -1;
  mfd_wipe = -1;
  mfd_blocked = false;
  mfd_ready = false;
  if(view == 0) {
    if(!power_.mfd.done && mode == 3) {
      mfd_blocked = true;
      if(power_.mfd.armed) {
        if(radar.start && radar.state) {
          radar.step(now);
        } else {
          radar.begin(now);
          radar_deadline = now + 70;
        }
        if(!radar.state) {
          power_.mfd.done = true;
        }
      }
      scanner_frame = radar.image();
    } else if(power_.mfd.armed) {
      if(!power_.mfd.done && now > radar_deadline) {
        power_.mfd.done = true;
      }
      if(sensor) {
        mfd_set = sensor == 1 ? 1 : 2;
        mfd_fault.ranges = mfd_dropout_ranges(sensor);
        mfd_fault.selectors = {mfd_set * 2, mfd_set * 2 + 1};
        mfd_fault.tick(sensor, now, random, &mfd_wipes[mfd_set]);
      }
      auto const &wipe{mfd_wipes[mfd_set]};
      mfd_blocked = mfd_fault.dark || wipe.state;
      if(mfd_blocked) {
        mfd_wipe = wipe.image();
      }
      mfd_ready = !mfd_blocked;
    }
  }
  if(view != 4) {
    if(sensor) {
      hdd_fault.tick(sensor, now, random);
    }
    hdd_dark = hdd_fault.dark;
  }
  // At death the outside camera takes over immediately. The HUD still
  // schedules its last dropout on that frame (1.1 0x43d715 to 0x43d785).
  if(view != 4 || transition || outside_entry) {
    if(sensor) {
      hud_fault.ranges = hud_dropout_ranges(sensor);
      hud_fault.tick(sensor, now, random);
    }
    hud_dark = hud_fault.dark;
    if(!hud_dark) {
      heading = power_.hud.heading(now, real_heading);
    }
  }
}
} // namespace earthsiege2

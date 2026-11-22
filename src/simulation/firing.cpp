#include "firing.h"
#include <algorithm>
#include <stdexcept>
#include "fixed_math.h"
namespace earthsiege2 {
auto world_travel_speed(int16_t speed, bool flyer)->int16_t {
  return flyer ? speed : wrap_word((2000 * int(speed)) >> 10);
}
auto player_firing_line(vec3<int32_t> const &position, int16_t heading, int16_t twist,
                        std::optional<vec3<int32_t>> target, bool fired)->std::vector<vec2<int32_t>> {
  if(!fired) {
    return {};
  }
  int count = 20;
  if(target) {
    vec3<int32_t> delta;
    for(size_t i = 0; i < delta.size(); ++i) {
      delta[i] = wrap_long(int64_t(position[i]) - (*target)[i]);
    }
    count = std::clamp(fast_distance(delta) >> 12, 1, 40);
  }
  auto step = transform_point({0, 4096, 0}, rotation_transform({0, 0, wrap_word(heading - twist)}));
  vec2<int32_t> point{position[0], position[1]};
  std::vector<vec2<int32_t>> points;
  points.reserve(count);
  for(int i = 0; i < count; ++i) {
    for(size_t axis = 0; axis < point.size(); ++axis) {
      point[axis] = wrap_long(int64_t(point[axis]) + step[axis]);
    }
    points.push_back(point);
  }
  return points;
}
namespace {
auto elf(int16_t id)->bool {
  return id == 6 || id == 22;
}
void next_cell(firing_state &s) {
  if(!s.cells) {
    throw std::runtime_error{"weapon animation has no frames"};
  }
  s.cell = uint16_t((s.cell + 1) % s.cells);
}
} // anonymous namespace
auto fire_weapon(weapon_state &w, firing_state &s, weapon_template const &t,
                 std::span<projectile_type const> projectiles, firing_context const &c)
->std::vector<shot_request> {
  if(w.projectile < 0 || size_t(w.projectile) >= projectiles.size()) {
    throw std::runtime_error{"firing weapon has no projectile"};
  }
  auto frame =
      compose_transforms(compose_transforms(rotation_transform({s.aim[0], 0, s.aim[1]}), c.bone), c.world);
  auto const &p = projectiles[w.projectile];
  vec3<int16_t> side{};
  switch(s.mounting) {
  case 0:
    side[2] = t.side[2];
    break;
  case 1:
    side[2] = wrap_word(-t.side[2]);
    break;
  case 2:
    side[0] = wrap_word(-t.side[0]);
    break;
  case 3:
    side[0] = t.side[0];
    break;
  default:
    break;
  }
  for(size_t i = 0; i < 3; ++i) {
    side[i] = wrap_word(side[i] + s.offset[i]);
  }
  auto position = [&](vec3<int16_t> local){
    vec3<int32_t> v;
    for(size_t i = 0; i < 3; ++i) {
      v[i] = wrap_word(local[i] + side[i]);
    }
    return transform_point(v, frame);
  };
  auto angles = transform_angles(frame);
  auto origin = position(t.muzzle);
  w.refire = wrap_word((int32_t(w.refire_scale) * t.refire) >> 10);
  w.recent = w.next_recent = true;
  std::vector<shot_request> shots;
  auto shot = [&](shot_kind kind, vec3<int32_t> at, int16_t power = 0){
    shot_request r;
    r.kind = kind;
    r.projectile = w.projectile;
    r.subtype = p.subtype;
    r.owner = c.owner;
    r.frame = frame;
    r.frame.translation = at;
    r.angles = angles;
    r.power = power;
    r.speed = c.travel_speed;
    if(kind == shot_kind::beam) {
      r.range = t.range;
    }
    shots.push_back(r);
  };
  if(ammunition_weapon(w.id)) {
    if(!c.unlimited) {
      w.rounds = std::max<int16_t>(0, wrap_word(w.rounds - t.shot_cost));
      if(!w.rounds) {
        s.selectable = false;
      }
    }
    if(p.type == 0) {
      shot(shot_kind::rocket, origin);
    } else {
      shot(shot_kind::bullet, origin);
      s.flash = s.mounting < 4 || s.flash;
    }
  } else if(elf(w.id)) {
    w.charge = wrap_word(w.charge - t.shot_cost);
    shot(shot_kind::beam, origin, 1200);
  } else {
    s.flash = s.mounting < 4 || s.flash;
    if(p.type == 4) {
      auto power = std::min(t.shot_cost, w.charge);
      w.charge = wrap_word(w.charge - power);
      shot(shot_kind::beam, origin, power);
    } else if(w.charge < t.shot_cost) {
      shot(shot_kind::powered, origin, w.charge);
      if(t.barrels == 3) {
        shot(shot_kind::powered, position({0, t.muzzle[1], t.muzzle[2]}), w.charge);
        shot(shot_kind::powered, position({wrap_word(-t.muzzle[0]), t.muzzle[1], t.muzzle[2]}), w.charge);
      }
      if(t.projectile == 19 && !s.deferred) {
        w.refire = t.refire >> 2;
        s.deferred = true;
      } else {
        s.deferred = false;
        w.charge = 0;
      }
    } else {
      w.charge = wrap_word(w.charge - t.shot_cost);
      shot(shot_kind::bullet, origin);
    }
  }
  return shots;
}
auto hold_trigger(weapon_state const &w, firing_state &s, bool pressed)->bool {
  if(!elf(w.id)) {
    return pressed;
  }
  if(w.id == 22) {
    s.spinning = s.latched = true;
  }
  if(s.latched) {
    if(!pressed) {
      if(s.mounting < 4) {
        s.cell = 0;
      }
      s.latched = false;
    }
    return pressed;
  }
  if(pressed) {
    if(!s.spinning) {
      s.spinning = true;
      s.spin_timer = 0;
    }
  } else if(s.spinning && s.mounting < 4) {
    s.cell = 0;
    s.spinning = false;
  }
  return false;
}
auto trigger_weapon(std::span<weapon_state> weapons, std::span<firing_state> states,
                    std::span<weapon_template const> types, std::span<projectile_type const> projectiles,
                    std::span<model_transform const> bones, model_transform const &world, size_t selected,
                    std::optional<size_t> linked, trigger_state &trigger, bool pressed, bool unlimited,
                    int owner, int16_t travel_speed)->trigger_result {
  trigger_result result;
  auto ready = [&](size_t i){ return weapon_ready(weapons[i], types[weapons[i].id]); };
  if(!ready(selected) || (linked && !ready(*linked)) ||
     !hold_trigger(weapons[selected], states[selected], pressed) ||
     (linked && !hold_trigger(weapons[*linked], states[*linked], pressed))) {
    return result;
  }
  auto fire = [&](size_t i){
    auto shots = fire_weapon(weapons[i], states[i], types[weapons[i].id], projectiles,
                             {world, bones[i], owner, unlimited, travel_speed});
    result.shots.insert(result.shots.end(), shots.begin(), shots.end());
  };
  fire(selected);
  result.fired = true;
  if(!ready(selected)) {
    trigger.single = false;
  }
  if(ammunition_kind(weapons[selected], projectiles) == 3) {
    trigger.eo = {1, 1};
  }
  if(linked) {
    fire(*linked);
    // The original checks the primary again, not the partner.
    if(!ready(selected)) {
      trigger.single = false;
    }
  }
  return result;
}
void begin_firing_tick(weapon_state const &w, firing_state &s, int16_t delta) {
  if(!w.destroyed && elf(w.id) && s.spinning) {
    s.spin_timer = countdown(s.spin_timer, delta);
    if(!s.spin_timer) {
      if(s.mounting >= 4 || s.cell == s.cells - 1) {
        s.latched = true;
        s.spinning = false;
      } else {
        next_cell(s);
        s.spin_timer = 0;
      }
    }
  }
}
auto end_firing_tick(weapon_state &w, firing_state &s, weapon_template const &t,
                     std::span<projectile_type const> projectiles, firing_context const &c)
->std::vector<shot_request> {
  if(!w.destroyed && s.flash) {
    next_cell(s);
    if(!s.cell) {
      s.flash = false;
    }
  }
  if(!w.refire && s.deferred) {
    return fire_weapon(w, s, t, projectiles, c);
  }
  return {};
}
} // namespace earthsiege2

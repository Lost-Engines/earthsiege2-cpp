#include "crew.h"
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto current_squad_member(saved_game &g, int member)->pilot_record & {
  return g.roster.at(member * 12 + g.members.at(member));
}
auto pilot_at_position(saved_game &g, int position)->pilot_record * {
  if(!position) {
    return &g.player;
  }
  for(int i = 0; i < 3; ++i) {
    if(auto &p = current_squad_member(g, i); p.position == position) {
      return &p;
  }
    }
  return nullptr;
}
auto pilot_in_bay(saved_game &g, int bay)->pilot_record * {
  if(bay < 0) {
    return nullptr;
  }
  if(g.player.bay == bay) {
    return &g.player;
  }
  for(int i = 0; i < 3; ++i) {
    if(auto &p = current_squad_member(g, i); p.bay == bay) {
      return &p;
  }
    }
  return nullptr;
}
void set_on_strength(saved_game &g, pilot_record &p, bool active) {
  if(bool(p.active) != active) {
    g.strength = wrap_word(g.strength + (active ? 1 : -1));
  }
  p.active = active;
}
void clear_bay_assignment(saved_game &g, int bay) {
  if(g.player.bay == bay) {
    g.player.bay = -1;
  }
  for(int i = 0; i < 3; ++i) {
    if(auto &p = current_squad_member(g, i); p.bay == bay) {
      p.bay = -1;
      set_on_strength(g, p, false);
    }
  }
}
void assign_pilot_bay(saved_game &g, int position, int bay) {
  auto *p = pilot_at_position(g, position);
  if(!p) {
    return;
  }
  clear_bay_assignment(g, bay);
  p->bay = bay;
  if(position) {
    set_on_strength(g, *p, position < g.positions && bay != -1);
  }
}
void assign_squad_member(saved_game &g, int position, int member, int bay) {
  if(!position) {
    return;
  }
  if(auto p = pilot_at_position(g, position)) {
    p->position = -1;
  }
  current_squad_member(g, member).position = position;
  assign_pilot_bay(g, position, bay);
}
void clear_crew_position(saved_game &g, int position) {
  if(position) {
    if(auto p = pilot_at_position(g, position)) {
      p->bay = -1;
      set_on_strength(g, *p, false);
      p->position = -1;
    }
  }
}
auto deployable(hangar_machine const &h)->bool {
  if(h.progress != 100) {
    return false;
  }
  for(int i : {0, 1, 5, 8}) {
    if(h.condition[13 + i] <= 50) {
      return false;
  }
    }
  return true;
}
} // namespace earthsiege2

#pragma once
#include "resources/save_game.h"
namespace earthsiege2 {
auto current_squad_member(saved_game &game, int member) -> pilot_record &;
auto pilot_at_position(saved_game &game, int position) -> pilot_record *;
auto pilot_in_bay(saved_game &game, int bay) -> pilot_record *;
void set_on_strength(saved_game &game, pilot_record &pilot, bool active);
void assign_pilot_bay(saved_game &game, int position, int bay);
void assign_squad_member(saved_game &game, int position, int member, int bay);
void clear_crew_position(saved_game &game, int position);
void clear_bay_assignment(saved_game &game, int bay);
auto deployable(hangar_machine const &machine) -> bool;
} // namespace earthsiege2

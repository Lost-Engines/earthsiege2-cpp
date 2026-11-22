#include "combat_scoring.h"
#include "simulation/fixed_math.h"
namespace earthsiege2 {
auto credit_neutralisation(kill_record &score, combatant const &a, combatant const &v,
                           combatant const *player, bool stopped)->credit_report {
  credit_report report;
  if(!stopped && a.group >= 0 && v.group >= 0 && a.side != v.side) {
    if(player && player->group == a.group && player->id != a.id) {
      report.attacker_message = 2;
    }
    if(unsigned(v.kind) < score.kills.size())
      score.kills[unsigned(v.kind)] = wrap_word(int(score.kills[unsigned(v.kind)]) + 1);
    score.scored = true ;
  }
  if(player && player->group >= 0 && player->group == v.group && player->id != v.id) {
    report.victim_message = v.destroyed ? 0x25 : 4;
    report.squadmate_downed = player->id == a.id;
  }
  return report;
}
} // namespace earthsiege2

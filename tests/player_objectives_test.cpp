#include <cstdlib>
#include <iostream>
#include "simulation/mission_logic.h"
using earthsiege2::binary_reader;
using earthsiege2::player_objective_input;
using earthsiege2::player_objective_state;
using earthsiege2::read_file;
using earthsiege2::tick_player_objectives;
using earthsiege2::vec3;
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"expected native player-think fixture"};
  }
  auto bytes = read_file(argv[1]);
  binary_reader f{bytes};
  auto magic = f.take(8);
  if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2PLY01") {
    f.fail("magic");
  }
  auto word{[&]{return f.integer<int32_t>();}};
  auto state{[&]{
    return player_objective_state{bool(word()), bool(word()), bool(word()), word(), word()};
  }};
  auto point{[&]{return vec3<int32_t>{word(), word(), word()};}};
  auto histories = word();
  auto steps = word();
  for(int h{0}; h < histories; ++h) {
    auto s = state();
    for(int t{0}; t < steps; ++t) {
      player_objective_input in;
      in.leader = word();
      in.kind = word();
      bool present = word();
      in.closing_route = word();
      bool selected = word();
      bool matches = word();
      in.selected_order_target = selected && matches;
      in.subject_dead = word();
      in.subject_waiting = word();
      in.position = point();
      auto wp = point();
      if(present) {
        in.waypoint = wp;
      }
      in.goal = point();
      in.subject = point();
      in.heading = word();
      in.twist = word();
      auto dt = word();
      auto expected = state();
      bool advance = word();
      auto count = word();
      std::vector<int> messages;
      while(count--) {
        messages.push_back(word());
      }
      auto actual = tick_player_objectives(s, in, dt);
      if(s.target_announced != expected.target_announced || s.goal_reached != expected.goal_reached ||
         s.datalink_complete != expected.datalink_complete || s.link_step != expected.link_step ||
         s.link_countdown != expected.link_countdown || actual.advance_route != advance ||
         actual.messages != messages) {
        f.fail("history " + std::to_string(h) + " step " + std::to_string(t));
      }
    }
  }
  f.require_end();
  std::cout << histories * steps << " original waypoint/objective observations match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

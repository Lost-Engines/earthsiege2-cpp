#include <cstdlib>
#include <iostream>
#include "simulation/squad_commands.h"
using earthsiege2::behaviour_family;
using earthsiege2::binary_reader;
using earthsiege2::broadcast_squad_command;
using earthsiege2::combatant;
using earthsiege2::herc_policy_state;
using earthsiege2::herc_state;
using earthsiege2::policy_health;
using earthsiege2::read_file;
using earthsiege2::receive_squad_command;
using earthsiege2::squad_command;
using earthsiege2::squad_command_state;
using earthsiege2::squad_command_world;
using earthsiege2::vec3;
struct test_world : squad_command_world {
  std::array<combatant, 6> units{};
  std::array<herc_policy_state, 6> policies{};
  std::array<squad_command_state, 6> squads{};
  std::array<size_t, 6> ids{0, 1, 2, 3, 4, 5};
  std::array<size_t, 4> group{3, 0, 4, 5};
  int acquired{0};
  int guarded{0};
  int selected{0};
  uint16_t jitter{0};
  std::vector<std::vector<int32_t>> events;
  auto actors() const->std::span<size_t const> override {
    return ids;
  }
  auto members(size_t) const->std::span<size_t const> override {
    return group;
  }
  auto unit(size_t id)->combatant & override {
    return units.at(id);
  }
  auto policy(size_t id)->herc_policy_state & override {
    return policies.at(id);
  }
  auto squad_state(size_t id)->squad_command_state & override {
    return squads.at(id);
  }
  auto player_selection() const->int override {
    return selected;
  }
  auto health(size_t) const->policy_health override {
    return {};
  }
  void install(size_t id, herc_state state) override {
    policies.at(id).brain.install(behaviour_family::herc, int16_t(state), jitter);
  }
  void select(size_t, int) override {
    throw std::runtime_error{"unexpected target selection"};
  }
  void initial(size_t id) override {
    events.push_back({0, int(id)});
  }
  void reassess(size_t) override {
    throw std::runtime_error{"unexpected reassess"};
  }
  void ordered(size_t id, int target) override {
    events.push_back({1, int(id), target});
  }
  auto acquire(size_t id, int16_t mask, int16_t cone)->int override {
    events.push_back({2, int(id), mask, cone});
    return acquired;
  }
  auto goal(size_t)->vec3<int32_t> override {
    throw std::runtime_error{"unexpected goal"};
  }
  auto defence(size_t, vec3<int32_t> const &)->int override {
    throw std::runtime_error{"unexpected defence"};
  }
  void contact(size_t, int) override {
    throw std::runtime_error{"unexpected contact"};
  }
  void message(size_t, int) override {
    throw std::runtime_error{"unexpected AI notification during command"};
  }
  void reply(size_t id, int value) override {
    events.push_back({3, int(id), value, 0});
  }
  auto guarded_unit(size_t)->int override {
    events.push_back({4});
    return guarded;
  }
};
int main(int argc, char **argv) try {
  if(argc != 2) {
    throw std::runtime_error{"squad fixture required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto m = f.take(8);
  if(std::string(m.begin(), m.end()) != "ES2SQD01") {
    throw std::runtime_error{"bad squad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  auto inputs{[&](test_world &w){
    for(int i{0}; i < 6; ++i) {
      auto &u{w.units[i]};
      u.id = i;
      for(auto &p : u.position) {
        p = word();
      }
      w.install(i, herc_state(word()));
      u.target = word();
      u.destroyed = word();
      u.immobile = word();
      u.unarmed = word();
      u.courtesy = word();
      w.policies[i].radar_enabled = word();
      u.order_verb = word();
    }
    w.selected = word();
    w.acquired = word();
    w.guarded = word();
    auto &p{w.policies[0]};
    auto &s{w.squads[0]};
    p.standing = word();
    s.required_tier = word();
    s.fire_at_will = word();
    p.force_radar = word();
    p.brain.countdown = word();
    p.accumulated = word();
    s.destination[0] = word();
    s.destination[1] = word();
    p.standing_target = word();
    s.guard_target = word();
    squad_command order;
    order.issuer = 3;
    for(auto &v : order.point) {
      v = word();
    }
    order.subject = word();
    int prior = word();
    order.verb = word();
    return std::pair{order, prior};
  }};
  int cases = word();
  for(int i{0}; i < cases; ++i) {
    test_world w;
    auto [order, prior] = inputs(w);
    bool answer = receive_squad_command(0, order, prior, w);
    auto const &p{w.policies[0]};
    auto const &s{w.squads[0]};
    std::array<int32_t, 14> actual{int(answer), p.brain.index, p.brain.countdown, p.standing,
                                   s.destination[0], s.destination[1], p.standing_target, s.guard_target,
                                   s.required_tier, w.units[0].courtesy, s.fire_at_will, p.force_radar,
                                   p.radar_enabled, p.accumulated};
    for(size_t j{0}; j < actual.size(); ++j) {
      int expected = word();
      if(actual[j] != expected) {
        throw std::runtime_error{"receiver case " + std::to_string(i) + " verb " +
                                 std::to_string(order.verb) + " field " + std::to_string(j) + " actual " +
                                 std::to_string(actual[j]) + " expected " + std::to_string(expected)};
      }
    }
    int count = word();
    std::vector<std::vector<int32_t>> events;
    for(int j{0}; j < count; ++j) {
      std::vector<int32_t> e{word()};
      int n = word();
      for(int k{0}; k < n; ++k) {
        e.push_back(word());
      }
      events.push_back(e);
    }
    if(events != w.events) {
      throw std::runtime_error{"receiver callbacks differ in case " + std::to_string(i)};
    }
  }
  int broadcasts = word();
  for(int i{0}; i < broadcasts; ++i) {
    test_world w;
    auto [order, prior] = inputs(w);
    std::array<int, 6> replies;
    for(auto &r : replies) {
      r = word();
    }
    std::vector<std::array<int, 2>> delivered;
    bool answer = broadcast_squad_command(w.group, order, w, [&](size_t id, int p){
      delivered.push_back({int(id), p});
      return replies.at(id);
    });
    if(answer != bool(word())) {
      throw std::runtime_error{"broadcast return differs"};
    }
    int count = word();
    std::vector<std::array<int, 2>> expected;
    for(int j{0}; j < count; ++j) {
      expected.push_back({word(), word()});
    }
    if(expected != delivered) {
      throw std::runtime_error{"broadcast ranking differs in case " + std::to_string(i)};
    }
  }
  f.require_end();
  std::cout << cases << " original command receivers and " << broadcasts << " broadcast orders match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

#include <cstdlib>
#include <iostream>
#include "resources/resource_store.h"
#include "simulation/fixed_math.h"
#include "simulation/ground_vehicle.h"
#include "simulation/walk_contacts.h"
using earthsiege2::binary_reader;
using earthsiege2::contact_body;
using earthsiege2::control_vehicle;
using earthsiege2::drive_vehicle;
using earthsiege2::follow_vehicle;
using earthsiege2::ground_vehicle_state;
using earthsiege2::move_vehicle;
using earthsiege2::point_bearing;
using earthsiege2::read_file;
using earthsiege2::vec2;
using earthsiege2::vec3;
using earthsiege2::vehicle_contact;
using earthsiege2::wrap_word;
namespace {
using words = std::vector<int32_t>;
auto integer(binary_reader &f)->int32_t {
  return f.integer<int32_t>();
}
template <class T, size_t N> void read(binary_reader &f, std::array<T, N> &v) {
  for(auto &x : v) {
    x = T(integer(f));
  }
}
auto read_state(binary_reader &f)->ground_vehicle_state {
  ground_vehicle_state s;
  read(f, s.position);
  read(f, s.angles);
  s.speed = integer(f);
  s.timer = integer(f);
  s.backing = integer(f);
  return s;
}
auto pack(ground_vehicle_state const &s)->words {
  return {s.position[0], s.position[1], s.position[2], s.angles[0], s.angles[1],
          s.angles[2], s.speed, s.timer, s.backing};
}
void same(words const &a, words const &b, std::string const &label) {
  if(a == b) {
    return;
  }
  std::cerr << label << "\nactual:";
  for(auto v : a) {
    std::cerr << ' ' << v;
  }
  std::cerr << "\nexpected:";
  for(auto v : b) {
    std::cerr << ' ' << v;
  }
  std::cerr << '\n';
  throw std::runtime_error{label};
}
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected vehicle fixtures"};
    }
    auto data = read_file(argv[1]);
    binary_reader f{data};
    f.take(8);
    auto count = integer(f);
    for(int i{0}; i < count; ++i) {
      auto label = "vehicle " + std::to_string(i);
      auto s = read_state(f);
      auto id = integer(f);
      auto first_kind = integer(f);
      bool armed = integer(f);
      bool dead = integer(f);
      bool target = integer(f);
      vec2<int16_t> turret;
      read(f, turret);
      auto radius = integer(f);
      auto delta = integer(f);
      bool blocked = integer(f);
      std::array<int32_t, 4> heights;
      read(f, heights);
      auto cursor = integer(f);
      std::vector<vec3<int32_t>> route(integer(f));
      for(auto &p : route) {
        read(f, p);
      }
      std::array<vec3<int32_t>, 3> offsets{};
      for(auto &p : offsets) {
        p[0] = integer(f);
        p[1] = integer(f);
      }
      std::array<ground_vehicle_state, 4> members;
      std::array<bool, 4> deaths;
      std::array<bool, 4> immobile;
      for(size_t j{0}; j < 4; ++j) {
        members[j] = read_state(f);
        deaths[j] = integer(f);
        immobile[j] = integer(f);
      }
      members[id] = s;
      deaths[id] = dead;
      std::vector<words> events;
      if(first_kind != 3) {
        events.push_back({0});
      } else {
        events.push_back({armed ? 1 : 0});
        if(armed && !target) {
          events.push_back({2, wrap_word(-turret[0]), turret[1]});
        }
        if(!dead) {
          auto navigate{[&](ground_vehicle_state &v){
            size_t leader{0};
            while(leader < 4 && (deaths[leader] || immobile[leader])) {
              ++leader;
            }
            if(leader == 4) {
              throw std::runtime_error{"no able leader"};
            }
            if(leader == size_t(id)) {
              if(size_t(cursor + 1) >= route.size()) {
                control_vehicle(v, 0, 0, delta);
              } else if(drive_vehicle(v, route[cursor + 1], point_bearing(route[cursor + 1], route[cursor]), 0,
                                    delta)) {
                ++cursor;
              }
            } else {
              follow_vehicle(v, members[leader], members[0].angles, id ? offsets[id - 1] : vec3<int32_t>{},
                             delta);
            }
          }};
          size_t samples{0};
          move_vehicle(
              s, int16_t(radius), navigate,
              [&](vec3<int32_t> const &p){
                auto z = heights.at(samples++);
                events.push_back({3, p[0], p[1], z});
                return z;
              },
              [&](ground_vehicle_state const &v){
                events.push_back({4, v.position[0], v.position[1], v.position[2], v.angles[0], v.angles[1],
                                  v.angles[2], blocked});
                return blocked;
              });
        }
      }
      same(pack(s), pack(read_state(f)), label + " state");
      same({cursor}, {integer(f)}, label + " cursor");
      auto size = integer(f);
      same({int(events.size())}, {size}, label + " events");
      for(int j{0}; j < size; ++j) {
        int kind = integer(f);
        words e{kind};
        int fields = kind < 2 ? 0 : kind == 2 ? 2 : kind == 3 ? 3 : 7;
        for(int k{0}; k < fields; ++k) {
          e.push_back(integer(f));
        }
        same(events[j], e, label + " event " + std::to_string(j));
      }
    }
    f.require_end();
    auto contacts_data = read_file(argv[2]);
    binary_reader cf{contacts_data};
    cf.take(8);
    int cases = integer(cf);
    for(int i{0}; i < cases; ++i) {
      std::string label = "contact " + std::to_string(i);
      std::vector<contact_body> bodies(integer(cf));
      bool volume = integer(cf);
      for(auto &b : bodies) {
        b.id = integer(cf);
        b.kind = integer(cf);
        read(cf, b.position);
        b.body_radius = integer(cf);
        b.collision_radius = integer(cf);
        b.waiting = integer(cf);
      }
      words bumped;
      std::vector<words> probes;
      bool hit = vehicle_contact(
          bodies[0], bodies, [&](int id){bumped.push_back(id);},
          [&](vec3<int32_t> const &p, int16_t r){
            probes.push_back({p[0], p[1], p[2], r});
            return volume;
          });
      same({hit}, {integer(cf)}, label + " blocked");
      words expected(integer(cf));
      for(auto &v : expected) {
        v = integer(cf);
      }
      same(bumped, expected, label + " bumped");
      int queries = integer(cf);
      same({int(probes.size())}, {queries}, label + " volume count");
      for(int j{0}; j < queries; ++j) {
        words e(4);
        for(auto &v : e) {
          v = integer(cf);
        }
        same(probes[j], e, label + " volume probe");
      }
    }
    cf.require_end();
    std::cout << cases << " original convoy collision tests match\n";

    std::cout << count << " complete original convoy ticks match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

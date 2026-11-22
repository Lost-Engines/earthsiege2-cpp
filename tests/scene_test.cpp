#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include "resources/binary_writer.h"
#include "simulation/mission_scene.h"

int main(int argc, char **argv) {
  using earthsiege2::binary_reader;
  using earthsiege2::binary_writer;
  using earthsiege2::crc32;
  using earthsiege2::read_file;
  using earthsiege2::read_mission_script;
  using earthsiege2::read_squad;
  using earthsiege2::resource_store;
  using earthsiege2::scene_loader;
  using earthsiege2::squad_data;
  using earthsiege2::write_squad;
  try {
    if(argc != 3) throw std::runtime_error{"expected resources and scene fixtures"};
    resource_store resources{argv[1]};
    scene_loader loader{resources};
    auto const data{read_file(argv[2])};
    binary_reader file{data};
    auto const blob{[&]{return file.take(file.integer<uint32_t>());}};
    auto const string{[&]{
      binary_reader value{blob()};
      return value.cstring();
    }};
    auto const count{file.integer<uint32_t>()};
    size_t actors{0};
    for(unsigned int i{0}; i < count; ++i) {
      auto const name{string()};
      auto const check{[&](int64_t actual, char const *field){
        auto const expected{file.integer<int32_t>()};
        if(actual != expected) throw std::runtime_error{name + ": " + field + " differs (" + std::to_string(actual) + " vs " + std::to_string(expected) + ")"};
      }};
      auto const script{read_mission_script(blob())};
      auto const squad_bytes{blob()};
      auto const squad{squad_bytes.empty() ? squad_data{} : read_squad(squad_bytes)};
      if(!squad_bytes.empty()) {
        auto const roundtrip{write_squad(squad)};
        if(!std::ranges::equal(roundtrip, squad_bytes)) throw std::runtime_error{"captured squad round trip differs"};
      }
      auto const scene{loader.load(script, squad.members)};
      check(scene.world, "world");
      check(scene.zone, "zone");
      auto const checksum{file.integer<uint32_t>()};
      binary_writer cells;
      for(auto const &c : scene.ground.surface_data()) {
        cells.integer(c.height);
        for(auto v : c.near_normal) cells.integer(v);
        for(auto v : c.far_normal) cells.integer(v);
        cells.integer(c.near_shade);
        cells.integer(c.far_shade);
        cells.integer<uint8_t>(c.diagonal | c.material << 2);
      }
      if(crc32(cells.take()) != checksum) throw std::runtime_error{name + ": flattened terrain differs"};
      check(scene.groups.size(), "group count");
      check(scene.actors.size(), "actor count");
      for(auto const &g : scene.groups) {
        check(static_cast<int16_t>(g.kind), "group kind");
        check(g.side, "side");
        check(g.formation, "formation");
        check(g.route, "route");
        check(g.deployment, "deployment");
        check(g.heading, "group heading");
        for(auto v : g.position) check(v, "group position");
        for(auto v : g.source_position) check(v, "source position");
        for(auto v : g.orders) check(v, "order");
        check(g.actors.size(), "members");
        for(auto v : g.actors) check(v, "member");
      }
      for(auto const &a : scene.actors) {
        check(static_cast<int16_t>(a.kind), "actor kind");
        check(a.group, "actor group");
        check(a.slot, "slot");
        check(a.roster, "roster");
        check(a.side, "side");
        check(a.condition, "condition");
        check(a.heading, "actor heading");
        check(a.waiting, "waiting");
        for(auto v : a.position) check(v, "actor position");
        check(a.root, "root");
        check(a.radius, "radius");
        check(a.ride, "ride");
        if(a.model != string()) throw std::runtime_error{name + ": actor model differs"};
        if(a.bank != string()) throw std::runtime_error{name + ": actor texture bank differs"};
        check(a.memberships.size(), "memberships");
        for(auto v : a.memberships) check(v, "membership");
        check(a.cells.size(), "cell count");
        for(auto const &p : a.cells) {
          for(auto v : p) check(v, "cell");
        }
        check(a.weapons.size(), "weapon count");
        for(auto const &w : a.weapons) {
          check(w.slot, "weapon slot");
          check(w.weapon, "weapon type");
        }
      }
      actors += scene.actors.size();
    }
    file.require_end();
    std::cout << count << " mission scenes and " << actors << " actor placements match the independent analysis\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

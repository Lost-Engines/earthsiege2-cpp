#include <cstdlib>
#include <iostream>
#include "resources/binary_reader.h"
#include "simulation/walk_contacts.h"
using earthsiege2::binary_reader;
using earthsiege2::contact_body;
using earthsiege2::random_state;
using earthsiege2::read_file;
using earthsiege2::slide_state;
using earthsiege2::vec3;
using earthsiege2::walk_contact_world;
using earthsiege2::walking_contact;
namespace {
struct world : walk_contact_world {
  bool hit{false};
  std::optional<vec3<int16_t>> slope;
  std::vector<int16_t> bumped;
  std::vector<std::vector<int64_t>> events;
  auto volume(vec3<int32_t> const &p, int16_t r)->bool override {
    events.push_back({0, p[0], p[1], p[2], r});
    return hit;
  }
  auto normal(vec3<int32_t> const &)->std::optional<vec3<int16_t>> override {
    return slope;
  }
  void bump(int id) override {
    bumped.push_back(int16_t(id));
  }
  void blast(int id, int16_t damage, vec3<int32_t> const &p, int16_t radius, int owner) override {
    events.push_back({1, id, damage, p[0], p[1], p[2], radius, owner});
  }
  void component(int id, int16_t part, int16_t damage) override {
    events.push_back({2, id, part, damage});
  }
  void shake(int value) override {
    events.push_back({3, value});
  }
  void local_sound(int id) override {
    events.push_back({4, id});
  }
};
} // anonymous namespace
int main(int argc, char **argv) {
  try {
    if(argc != 2) {
      throw std::runtime_error{"expected original contact fixture"};
    }
    auto data = read_file(argv[1]);
    binary_reader f{data, "contacts"};
    auto magic = f.take(8);
    if(std::string_view{reinterpret_cast<char const *>(magic.data()), 8} != "ES2CON01") {
      f.fail("magic");
    }
    auto count = f.integer<uint32_t>();
    for(uint32_t i{0}; i < count; ++i) {
      random_state random{f.integer<int16_t>()};
      std::vector<contact_body> bodies(f.integer<uint8_t>());
      for(auto &a : bodies) {
        a.id = f.integer<int16_t>();
        a.kind = f.integer<int16_t>();
        for(auto &x : a.position) {
          x = f.integer<int32_t>();
        }
        for(auto &x : a.angles) {
          x = f.integer<int16_t>();
        }
        a.speed = f.integer<int16_t>();
        a.mass = f.integer<int16_t>();
        a.eye_height = f.integer<int16_t>();
        a.body_radius = f.integer<int16_t>();
        a.collision_radius = f.integer<int16_t>();
        a.waiting = f.integer<uint8_t>();
        a.player = f.integer<uint8_t>();
      }
      world w;
      slide_state slide;
      if(f.integer<uint8_t>()) {
        w.slope.emplace();
        for(auto &x : *w.slope) {
          x = f.integer<int16_t>();
        }
      }
      w.hit = f.integer<uint8_t>();
      slide.active = f.integer<uint8_t>();
      for(auto &x : slide.velocity) {
        x = f.integer<int32_t>();
      }
      slide.previous_height = f.integer<int32_t>();
      slide.difficulty = f.integer<uint8_t>();
      auto result = walking_contact(bodies[0], bodies, slide, random, w);
      auto check{[&]<typename T>(T actual, std::string const &label){
        auto expected = f.integer<T>();
        if(expected != actual) {
          f.fail("case " + std::to_string(i) + " " + label);
        }
      }};
      check(uint8_t(result.blocked), "blocked");
      check(int16_t(result.building.value_or(-1)), "building");
      check(uint8_t(slide.active), "sliding");
      for(auto x : slide.velocity) {
        check(x, "slide velocity");
      }
      check(uint8_t(w.bumped.size()), "bump count");
      for(auto id : w.bumped) {
        check(id, "bumped");
      }
      check(uint8_t(w.events.size()), "event count");
      for(auto const &actual : w.events) {
        auto kind = f.integer<uint8_t>();
        std::vector<int64_t> expected{kind};
        auto shorts{[&](int n){
          while(n--) {
            expected.push_back(f.integer<int16_t>());
          }
        }};
        auto longs{[&](int n){
          while(n--) {
            expected.push_back(f.integer<int32_t>());
          }
        }};
        if(kind == 0) {
          longs(3);
          shorts(1);
        } else if(kind == 1) {
          shorts(2);
          longs(3);
          shorts(2);
        } else {
          shorts(kind == 2 ? 3 : 1);
        }
        if(expected != actual) {
          f.fail("case " + std::to_string(i) + " event " + std::to_string(kind));
        }
      }
      for(auto x : random.snapshot().words) {
        check(x, "random word");
      }
      check(uint8_t(random.snapshot().first), "random first");
      check(uint8_t(random.snapshot().second), "random second");
    }
    f.require_end();
    contact_body off_map;
    off_map.player = true;
    slide_state off_map_slide;
    world empty_world;
    random_state random;
    if(!walking_contact(off_map, {}, off_map_slide, random, empty_world).blocked) {
      throw std::runtime_error{"missing terrain normal must block safely"};
    }
    std::cout << count << " original contact, momentum and sliding cases match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

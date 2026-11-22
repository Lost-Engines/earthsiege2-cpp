#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include "campaign/crew.h"
#include "campaign/economy.h"
using earthsiege2::assign_pilot_bay;
using earthsiege2::assign_squad_member;
using earthsiege2::binary_reader;
using earthsiege2::campaign_catalog;
using earthsiege2::campaign_economy;
using earthsiege2::clear_crew_position;
using earthsiege2::read_file;
using earthsiege2::read_save;
using earthsiege2::resource_store;
using earthsiege2::write_save;
int main(int argc, char **argv) {
  try {
    if(argc != 3) {
      throw std::runtime_error{"expected data and native hangar fixtures"};
    }
    resource_store resources{argv[1]};
    campaign_catalog catalog{resources};
    campaign_economy economy{resources, catalog};
    auto data = read_file(argv[2]);
    binary_reader f{data, "native hangar"};
    auto magic = f.take(8);
    std::string_view version{reinterpret_cast<char const *>(magic.data()), magic.size()};
    if(version != "ES2HNG01" && version != "ES2HNG02") {
      f.fail("magic");
    }
    auto blob{[&]{return f.take(f.integer<uint32_t>());}};
    auto count = f.integer<uint32_t>();
    for(unsigned i{0}; i < count; ++i) {
      auto op = f.integer<int16_t>(), row = f.integer<int16_t>(), member = f.integer<int16_t>(),
           bay = f.integer<int16_t>();
      auto game = read_save(blob());
      auto expected = blob();
      if(op == 0) {
        assign_pilot_bay(game, row, bay);
      }
      if(op == 1) {
        assign_squad_member(game, row, member, bay);
      }
      if(op == 2) {
        clear_crew_position(game, row);
      }
      auto actual = write_save(game);
      if(!std::ranges::equal(actual, expected)) {
        std::ofstream a{"hangar-actual.sav", std::ios::binary};
        std::ofstream e{"hangar-expected.sav", std::ios::binary};
        a.write(reinterpret_cast<char const *>(actual.data()), actual.size());
        e.write(reinterpret_cast<char const *>(expected.data()), expected.size());
        throw std::runtime_error{"crew case " + std::to_string(i) + " / operation " + std::to_string(op) +
                                 " / row " + std::to_string(row) + " differs"};
      }
    }
    auto repairs = f.integer<uint32_t>();
    for(unsigned i{0}; i < repairs; ++i) {
      auto type = f.integer<int16_t>();
      auto category = f.integer<int16_t>();
      auto index = f.integer<int16_t>();
      auto h = catalog.practice_fits.at(type);
      for(auto &v : h.condition) {
        v = f.integer<int16_t>();
      }
      auto cost = f.integer<uint32_t>();
      std::array<int16_t, 33> expected;
      for(auto &v : expected) {
        v = f.integer<int16_t>();
      }
      auto quote = economy.item_repair_cost(h, category, index);
      auto actual = economy.repair_item(h, category, index);
      if(uint32_t(quote) != cost || uint32_t(actual) != cost || h.condition != expected) {
        throw std::runtime_error{"repair case " + std::to_string(i) + " / type " + std::to_string(type) +
                                 " / category " + std::to_string(category) + " / index " +
                                 std::to_string(index) + ": expected cost " + std::to_string(cost) +
                                 ", actual " + std::to_string(actual)};
      }
    }
    auto fittings = version == "ES2HNG02" ? f.integer<uint32_t>() : 0;
    for(unsigned i{0}; i < fittings; ++i) {
      auto bay = f.integer<int16_t>();
      auto slot = f.integer<int16_t>();
      auto weapon = f.integer<int16_t>();
      auto game = read_save(blob());
      auto expected = blob();
      economy.fit_weapon(game, bay, slot, weapon);
      if(!std::ranges::equal(write_save(game), expected)) {
        f.fail("original weapon fit " + std::to_string(i) + " save differs");
      }
    }
    f.require_end();
    std::cout << count << " original crew edits and " << repairs
              << " original component repair steps and " << fittings << " original weapon fits match\n";
  } catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }
}

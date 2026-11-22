#include <cstdlib>
#include <iostream>
#include "render/flash_comm.h"
#include "resources/resource_store.h"
using earthsiege2::binary_reader;
using earthsiege2::flash_comm;
using earthsiege2::read_file;
using earthsiege2::read_string_groups;
using earthsiege2::resource_store;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"flash fixture and resources required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto m = f.take(8);
  if(std::string(m.begin(), m.end()) != "ES2FCM01") {
    throw std::runtime_error{"bad flash fixture"};
  }
  resource_store resources{argv[2]};
  auto strings = read_string_groups(resources.read("str/strings0.str"));
  auto word = [&]{ return f.integer<int32_t>(); };
  int count = word();
  for(int i = 0; i < count; ++i) {
    flash_comm page;
    page.row = word();
    for(auto &b : page.flags) {
      b = word();
    }
    int before = word(), after = word();
    if(page.verb(page.row) != before) {
      throw std::runtime_error{"flash verb mismatch"};
    }
    page.transmitted(true);
    if(page.verb(page.row) != after) {
      throw std::runtime_error{"flash toggle mismatch"};
    }
    for(auto b : page.flags) {
      if(b != word()) {
        throw std::runtime_error{"flash state mismatch"};
    }
      }
  }
  int paints = word();
  for(int i = 0; i < paints; ++i) {
    flash_comm page;
    page.selected = word();
    for(auto &b : page.flags) {
      b = word();
    }
    bool pressed = word();
    auto actual = page.paint(strings.at(0), pressed);
    int n = word();
    std::vector<std::vector<int32_t>> expected;
    for(int j = 0; j < n; ++j) {
      int len = word();
      std::vector<int32_t> command;
      for(int k = 0; k < len; ++k) {
        command.push_back(word());
      }
      expected.push_back(command);
    }
    if(expected != actual) {
      throw std::runtime_error{"flash paint mismatch " + std::to_string(i)};
    }
  }
  for(int row = 0; row < 6; ++row) {
    if(flash_comm::hit(6, 29 + row * 14) != row || flash_comm::hit(190, 42 + row * 14) != row) {
      throw std::runtime_error{"inclusive Flash Comm row boundary wrong"};
    }
  }
  f.require_end();
  std::cout << count << " original toggles and " << paints << " original paint plans match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

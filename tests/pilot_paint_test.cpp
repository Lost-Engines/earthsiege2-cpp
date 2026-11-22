#include <cstdlib>
#include <iostream>
#include "render/squad_communications.h"
using earthsiege2::binary_reader;
using earthsiege2::pilot_caption_plan;
using earthsiege2::read_file;
using earthsiege2::read_font;
using earthsiege2::resource_store;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"fixture and resources required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  resource_store resources{argv[2]};
  auto face = read_font(resources.read("hfn/cpred.hfn"));
  std::array<uint8_t, 27> colours;
  binary_reader palette{resources.read("dat/colors.dat")};
  for(auto &c : colours) {
    c = uint8_t(palette.integer<int16_t>());
  }
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2PIL01") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  int count = word();
  for(int i{0}; i < count; ++i) {
    int slot = word();
    int top = word();
    int bottom = word();
    int mode = word();
    bool disabled = word();
    bool transition = word();
    auto len = word();
    auto b = f.take(len);
    std::string text(b.begin(), b.end());
    std::vector<std::vector<int32_t>> actual;
    std::vector<std::vector<int32_t>> expected;
    if(mode != 1 && !disabled && !transition) {
      actual = pilot_caption_plan(text, slot, {0, top, 640, bottom}, face, colours);
    }
    int n = word();
    while(n--) {
      std::vector<int32_t> command;
      len = word();
      while(len--) {
        command.push_back(word());
      }
      expected.push_back(command);
    }
    if(actual != expected) {
      throw std::runtime_error{"pilot caption mismatch " + std::to_string(i)};
    }
  }
  f.require_end();
  std::cout << count << " native pilot caption plans match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

#include <cstdlib>
#include <iostream>
#include "render/training_text.h"
#include "resources/artwork.h"
#include "resources/resource_store.h"
using earthsiege2::binary_reader;
using earthsiege2::read_file;
using earthsiege2::read_font;
using earthsiege2::resource_store;
using earthsiege2::wrap_training_text;
int main(int argc, char **argv) try {
  if(argc != 3) {
    throw std::runtime_error{"fixture and resources required"};
  }
  auto data = read_file(argv[1]);
  binary_reader f{data};
  resource_store resources{argv[2]};
  auto face = read_font(resources.read("hfn/white.hfn"));
  auto magic = f.take(8);
  if(std::string(magic.begin(), magic.end()) != "ES2TRN01") {
    throw std::runtime_error{"bad fixture"};
  }
  auto word{[&]{return f.integer<int32_t>();}};
  auto text{[&]{
    auto n = word();
    auto b = f.take(n);
    return std::string(b.begin(), b.end());
  }};
  int count = word();
  for(int i{0}; i < count; ++i) {
    word();
    word();
    int scale = word();
    int n = word();
    std::vector<std::string> sentences;
    while(n--) {
      sentences.push_back(text());
    }
    auto actual = wrap_training_text(sentences, scale ? 80 : 60);
    n = word();
    int best = word();
    int width = word();
    int height = word();
    std::vector<std::string> expected;
    while(n--) {
      expected.push_back(text());
    }
    int measured = actual.widest < 0 ? 0 : face.text_width(actual.lines.at(actual.widest));
    if(actual.lines != expected || actual.widest != best || width != measured ||
       height != int(actual.lines.size() + 1) * (8 << scale)) {
      throw std::runtime_error{"training layout mismatch " + std::to_string(i)};
    }
  }
  f.require_end();
  std::cout << count << " original training layouts match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

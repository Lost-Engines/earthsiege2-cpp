#include <cstdlib>
#include <iostream>
#include "render/model_bounds.h"
#include "resources/archive.h"
using earthsiege2::binary_reader;
using earthsiege2::camera_projection;
using earthsiege2::model_visibility;
using earthsiege2::read_file;
using earthsiege2::rectangle;
using earthsiege2::vec3;
int main(int argc, char **argv) try {
  if(argc != 2) throw std::runtime_error{"expected original bounds fixture"};
  auto data = read_file(argv[1]);
  binary_reader f{data};
  auto count = f.integer<uint32_t>();
  for(unsigned i = 0; i < count; ++i) {
    camera_projection p;
    p.perspective_shift = f.integer<int32_t>();
    p.near_distance = f.integer<int32_t>();
    p.orthographic_divisor = f.integer<int32_t>();
    for(auto &v : p.centre) v = f.integer<int32_t>();
    rectangle b;
    for(auto v : {&b.left, &b.top, &b.right, &b.bottom}) *v = f.integer<int32_t>();
    vec3<int32_t> centre;
    for(auto &v : centre) v = f.integer<int32_t>();
    auto radius = int16_t(f.integer<int32_t>());
    auto expected = f.integer<int32_t>();
    auto actual = model_visibility(centre, radius, p, b);
    if(actual != expected) f.fail("case " + std::to_string(i) + ": " + std::to_string(actual) + " vs " + std::to_string(expected));
  }
  f.require_end();
  std::cout << count << " original model visibility results match\n";
} catch(std::exception const &e) {
  std::cerr << e.what() << '\n';
  return EXIT_FAILURE;
}

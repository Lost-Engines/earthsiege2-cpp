#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include "resources/binary_reader.h"
#include "simulation/fixed_math.h"
#include "simulation/model_math.h"
#include "simulation/random_state.h"

namespace {

void check(int32_t actual, int32_t expected, std::string const &name) {
  if(actual != expected) throw std::runtime_error{name + ": " + std::to_string(actual) + " != " + std::to_string(expected)};
}

template<typename T, size_t N>
auto array(earthsiege2::binary_reader &file)->std::array<T, N> {
  std::array<T, N> out{};
  for(auto &v : out) v = static_cast<T>(file.integer<int32_t>());
  return out;
}

void transform(earthsiege2::binary_reader &file, earthsiege2::model_transform const &value) {
  for(auto v : value.basis) check(v, file.integer<int32_t>(), "transform basis");
  check(value.type, file.integer<int32_t>(), "transform type");
  for(auto v : value.translation) check(v, file.integer<int32_t>(), "transform translation");
}

} // anonymous namespace

int main(int argc, char **argv) {
  try {
    if(argc != 2) throw std::runtime_error{"expected fixture path"};
    auto const data{earthsiege2::read_file(argv[1])};
    earthsiege2::binary_reader file{data, "math fixtures"};
    auto const native_count{file.integer<int32_t>()};
    for(int i{0}; i < native_count; ++i) {
      auto const angles{array<int16_t, 3>(file)};
      auto const t{earthsiege2::rotation_transform(angles)};
      for(auto v : t.basis) check(v, file.integer<int32_t>(), "native rotation " + std::to_string(i));
      check(t.type, file.integer<int32_t>(), "native rotation type");
      auto const vector{earthsiege2::rotate_vector({0, 4096, 0}, t)};
      for(auto v : vector) check(v, file.integer<int32_t>(), "native vector");
    }
    auto const transform_count{file.integer<int32_t>()};
    for(int i{0}; i < transform_count; ++i) {
      auto a{earthsiege2::rotation_transform(array<int16_t, 3>(file))};
      auto b{earthsiege2::rotation_transform(array<int16_t, 3>(file))};
      a.translation = array<int32_t, 3>(file);
      b.translation = array<int32_t, 3>(file);
      auto const point{array<int32_t, 3>(file)};
      transform(file, earthsiege2::compose_transforms(a, b));
      for(auto v : earthsiege2::transform_point(point, a)) check(v, file.integer<int32_t>(), "transformed point");
      transform(file, earthsiege2::inverse_transform(a));
      for(auto v : earthsiege2::transform_angles(a)) check(v, file.integer<int32_t>(), "Euler recovery");
    }
    auto const arithmetic_count{file.integer<int32_t>()};
    for(int i{0}; i < arithmetic_count; ++i) {
      auto const args{array<int32_t, 8>(file)};
      check(earthsiege2::integrate(args[0], args[1]), file.integer<int32_t>(), "integrator");
      check(earthsiege2::countdown(args[2], args[1]), file.integer<int32_t>(), "word countdown");
      check(earthsiege2::countdown_long(args[5], args[1]), file.integer<int32_t>(), "long countdown");
      auto const [value, distance]{earthsiege2::approach(args[2], args[3], args[4])};
      check(value, file.integer<int32_t>(), "approach value");
      check(distance, file.integer<int32_t>(), "approach distance");
      check(earthsiege2::fast_distance_2d(args[5], args[6]), file.integer<int32_t>(), "2D distance");
      check(earthsiege2::fast_distance({args[5], args[6], args[7]}), file.integer<int32_t>(), "3D distance");
      check(earthsiege2::fixed_multiply(args[5], args[6], 16), file.integer<int32_t>(), "fixed multiply");
    }
    earthsiege2::random_state random;
    auto const draws{file.integer<int32_t>()};
    for(int i{0}; i < draws; ++i) check(random.next(), file.integer<int32_t>(), "RNG draw");
    file.require_end();
    std::cout << native_count << " native transforms, " << transform_count << " compositions, " << arithmetic_count << " arithmetic sets, " << draws << " RNG draws agree\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

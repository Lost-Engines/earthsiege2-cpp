#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include "resources/mission.h"
#include "resources/resource_store.h"

namespace {

auto block(earthsiege2::binary_reader &file)->earthsiege2::bytes {
  return file.take(file.integer<uint32_t>());
}

auto random_state(earthsiege2::binary_reader &file)->earthsiege2::random_state::state {
  earthsiege2::random_state::state state;
  for(auto &value : state.words) value = file.integer<uint16_t>();
  state.first = file.integer<uint8_t>();
  state.second = file.integer<uint8_t>();
  return state;
}

void identical(earthsiege2::bytes actual, earthsiege2::bytes expected, std::string const &label) {
  auto const [a, b]{std::ranges::mismatch(actual, expected)};
  if(a != actual.end() || b != expected.end()) {
    throw std::runtime_error{label + " differs at byte " + std::to_string(a - actual.begin()) + " (" + std::to_string(actual.size()) + " vs " + std::to_string(expected.size()) + " bytes)"};
  }
}

} // anonymous namespace

int main(int argc, char **argv) {
  try {
    if(argc != 4) throw std::runtime_error{"expected data, mission and debrief fixtures"};
    earthsiege2::resource_store resources{argv[1]};
    auto const data{earthsiege2::read_file(argv[2])};
    earthsiege2::binary_reader file{data, "mission fixtures"};
    auto const count{file.integer<uint32_t>()};
    for(unsigned int i{0}; i < count; ++i) {
      earthsiege2::binary_reader name{block(file)};
      auto const key{name.cstring()};
      auto const stage{file.integer<int16_t>()};
      auto const difficulty{file.integer<int16_t>()};
      earthsiege2::mission_compile_state state;
      for(auto &value : state.flags) value = file.integer<int16_t>();
      std::array<int16_t, 1000> flags_after;
      for(auto &value : flags_after) value = file.integer<int16_t>();
      state.random = earthsiege2::random_state{random_state(file)};
      auto const rng_after{random_state(file)};
      earthsiege2::mission_table conditions(file.integer<uint16_t>());
      for(auto &condition : conditions) {
        for(int n{0}; n < 7; ++n) condition.push_back(file.integer<int16_t>());
      }
      auto const movie{file.integer<int16_t>()};
      auto const expected_script{block(file)};
      auto const expected_text{block(file)};
      auto const source{earthsiege2::read_mission_source(resources.read(key, earthsiege2::program::shell))};
      auto const text{resources.read(key.substr(0, key.size() - 4) + ".eng", earthsiege2::program::shell)};
      auto compiled{earthsiege2::compile_mission(source, text, state)};
      auto &header{compiled.script.header};
      header[0] = stage > 0 ? stage - 1 : 1;
      header[5] = header[6] = header[8] = header[9] = 0;
      header[7] = difficulty;
      auto const script{earthsiege2::write_mission_script(compiled.script)};
      identical(script, expected_script, key + " script");
      identical(earthsiege2::write_mission_text(compiled.text), expected_text, key + " text");
      if(earthsiege2::read_mission_text(expected_text) != compiled.text) throw std::runtime_error{key + " compiled mission text reader differs"};
      if(i == 0) {
        auto reused = earthsiege2::write_mission_text({"Long text from a previous mission."});
        auto replacement = earthsiege2::write_mission_text({"SHORT"});
        std::copy(replacement.begin(), replacement.end(), reused.begin());
        if(earthsiege2::read_mission_text(reused) != std::vector<std::string>{"SHORT"}) {
          throw std::runtime_error{"old mission text was read beyond the new resource extent"};
        }
        bool truncated{false};
        try {
          earthsiege2::read_mission_text(earthsiege2::bytes{replacement}.first(replacement.size() - 1));
        } catch(std::runtime_error const &) {
          truncated = true;
        }
        if(!truncated) {
          throw std::runtime_error{"truncated mission text was accepted"};
        }
      }
      identical(earthsiege2::write_mission_script(earthsiege2::read_mission_script(script)), script, key + " round trip");
      auto const &rng{state.random.snapshot()};
      if(rng.words != rng_after.words || rng.first != rng_after.first || rng.second != rng_after.second) throw std::runtime_error{key + " random state differs"};
      if(state.flags != flags_after) throw std::runtime_error{key + " flags differ"};
      if(compiled.conditions != conditions) throw std::runtime_error{key + " surviving conditions differ"};
      if((compiled.text_package ? compiled.text_package->back() : -1) != movie) throw std::runtime_error{key + " movie differs"};
    }
    file.require_end();
    auto const debrief_data{earthsiege2::read_file(argv[3])};
    earthsiege2::binary_reader debriefs{debrief_data, "debrief fixtures"};
    auto const debrief_count{debriefs.integer<uint32_t>()};
    for(unsigned int i{0}; i < debrief_count; ++i) {
      earthsiege2::binary_reader name{block(debriefs)};
      auto const key{name.cstring()};
      earthsiege2::mission_compile_state state;
      for(auto &value : state.flags) value = debriefs.integer<int16_t>();
      auto const flags{state.flags};
      state.random = earthsiege2::random_state{random_state(debriefs)};
      auto const rng_after{random_state(debriefs)};
      std::array<int16_t, 30> lines;
      for(auto &value : lines) value = debriefs.integer<int16_t>();
      auto const movie{debriefs.integer<int16_t>()};
      auto const expected_text{block(debriefs)};
      auto const source{earthsiege2::read_mission_source(resources.read(key, earthsiege2::program::shell))};
      auto const text{resources.read(key.substr(0, key.size() - 4) + ".eng", earthsiege2::program::shell)};
      auto const result{earthsiege2::compile_debrief(source, text, state)};
      if(!result || result->lines != lines || result->movie != movie) {
        if(result) {
          std::cerr << "case " << i << " expected movie " << movie << " got " << result->movie << "\nexpected:";
          for(auto v : lines) std::cerr << ' ' << v;
          std::cerr << "\nactual:";
          for(auto v : result->lines) std::cerr << ' ' << v;
          std::cerr << '\n';
        }
        throw std::runtime_error{key + " debrief selection differs"};
      }
      identical(earthsiege2::write_mission_text(result->text), expected_text, key + " debrief text");
      auto const &rng{state.random.snapshot()};
      if(rng.words != rng_after.words || rng.first != rng_after.first || rng.second != rng_after.second) throw std::runtime_error{key + " debrief random state differs"};
      if(state.flags != flags) throw std::runtime_error{key + " debrief changed flags"};
    }
    debriefs.require_end();
    std::cout << debrief_count << " debrief selections and RNG states match original VSHELL\n";
    bool rejected{false};
    try {
      earthsiege2::read_mission_source(resources.read("msn/demo2.msn", earthsiege2::program::shell));
    } catch(std::runtime_error const &) {
      rejected = true;
    }
    if(!rejected) throw std::runtime_error{"truncated leftover DEMO2 was accepted"};
    std::cout << count << " complete missions, briefing text, conditions, flags and RNG states match original VSHELL\n";
    return EXIT_SUCCESS;
  } catch(std::exception const &error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

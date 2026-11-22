// Loading/merge rules adapted from Herculan's MissionGenerator.cs (MIT).
// See licenses/HERCULAN-LICENSE.txt; native VSHELL captures verify the output.
#include <algorithm>
#include <bit>
#include <stdexcept>
#include <utility>
#include "mission.h"
#include "simulation/fixed_math.h"

namespace earthsiege2 {
namespace {

using record = mission_record;
using table = mission_table;

auto reference(table const &rows, int16_t id, bool exported = true)->int16_t {
  if(id == -1) return -1;
  int index{0};
  for(auto const &r : rows) {
    if(r[0] == -1) {
      if(!exported) ++index;
    } else {
      if(r[0] == id) return static_cast<int16_t>(index);
      ++index;
    }
  }
  return -1;
}

void copy(record &to, record const &from, size_t first, size_t amount) {
  std::copy_n(from.begin() + first, amount, to.begin() + first);
}

void overlay(record &to, record const &from, size_t first, size_t amount, int16_t unset = -1) {
  for(size_t i{first}; i < first + amount; ++i) {
    if(from[i] != unset) to[i] = from[i];
  }
}

auto compare(int16_t value, int16_t operand, int16_t operation)->bool {
  switch(operation) {
  case 0x119:
    return value == operand;
  case 0x11a:
    return value != operand;
  case 0x11b:
    return value < operand;
  case 0x11c:
    return value <= operand;
  case 0x11d:
    return value > operand;
  case 0x11e:
    return value >= operand;
  default:
    return false;
  }
}

class compiler {
private:
  mission_source const &source;
  mission_compile_state &state;
  std::array<table, 17> kept;
  std::vector<std::pair<int16_t, std::string>> strings;

  auto gate(int16_t id) const->bool {
    return id == -1 || std::ranges::any_of(kept[0], [id](auto const &r){return r[0] == id;});
  }

  void conditions() {
    for(auto r : source.tables[0]) {
      bool accept{false};
      switch(r[2]) {
      case 0:
        if(gate(r[1])) {
          r[4] = compare(state.flags.at(static_cast<size_t>(r[3])), r[5], r[4]);
          accept = r[4] != 0;
        }
        break;
      case 1:
        if(gate(r[1])) {
          r[4] = state.random.bounded(r[3]);
          accept = true;
        }
        break;
      case 2:
        for(auto const &parent : kept[0]) {
          if(parent[0] != r[1]) continue;
          accept = parent[2] == 3 || (parent[2] == 1 && static_cast<uint16_t>(r[3]) <= parent[4] && parent[4] <= static_cast<uint16_t>(r[4]));
          if(parent[2] == 1 || parent[2] == 3) break;
        }
        break;
      case 3:
        accept = gate(r[1]);
        break;
      default:
        throw std::runtime_error{"unknown mission condition type"};
      }
      if(accept) kept[0].push_back(std::move(r));
    }
  }

  auto variant(size_t which, int16_t key)->record const * {
    /// A request draws anew; a gap in one parent's ranges tries the next parent with that key.
    for(auto &parent : kept[0]) {
      if(parent[2] != 3 || parent[3] != key) continue;
      parent[6] = state.random.bounded(parent[5]);
      for(auto const &child : kept[0]) {
        if(child[2] != 2 || child[1] != parent[0] || parent[6] < static_cast<uint16_t>(child[3]) || parent[6] > static_cast<uint16_t>(child[4])) continue;
        for(auto const &r : kept[which]) {
          if(r[1] == child[0]) return &r;
        }
        throw std::runtime_error{"mission variant has no preceding template"};
      }
    }
    throw std::runtime_error{"mission variant has no eligible interval"};
  }

  auto ref(size_t which, int16_t id) const->int16_t {
    return reference(kept[which], id);
  }

  void remap(record &r, size_t at, size_t which) const {
    r[at] = ref(which, r[at]);
  }

  auto subject(int16_t kind, int16_t id, bool groups = true) const->int16_t {
    if(kind == 0 && groups) return ref(15, id);
    if(kind >= 1 && kind <= 3) return ref(10 + kind, id);
    return id;
  }

  void merge(size_t which, record r) {
    auto const index{reference(kept[which], r[0], false)};
    if(index < 0) {
      kept[which].push_back(std::move(r));
      return;
    }
    auto &old{kept[which][index]};
    switch(which) {
    case 2:
    case 5:
    case 6:
    case 7:
    case 8:
      old = std::move(r);
      break;
    case 9:
      overlay(old, r, 3, 10);
      overlay(old, r, 14, 25);
      overlay(old, r, 39, 1, 0);
      overlay(old, r, 40, 1);
      break;
    case 10:
      overlay(old, r, 3, 1);
      overlay(old, r, 4, 1, 0);
      overlay(old, r, 5, 10);
      break;
    case 11:
      overlay(old, r, 4, 20, 0);
      overlay(old, r, 24, 13);
      overlay(old, r, 38, 20);
      overlay(old, r, 58, 10, 5);
      overlay(old, r, 68, 1, 2);
      overlay(old, r, 69, 2);
      overlay(old, r, 71, 1, 100);
      break;
    case 12:
      overlay(old, r, 4, 20, 0);
      overlay(old, r, 24, 3);
      overlay(old, r, 28, 22);
      overlay(old, r, 50, 1, 100);
      break;
    case 13:
      overlay(old, r, 4, 3);
      overlay(old, r, 8, 22);
      overlay(old, r, 30, 1, 100);
      break;
    case 14:
      overlay(old, r, 4, 7);
      break;
    case 15:
      overlay(old, r, 3, 20, 0);
      overlay(old, r, 23, 37);
      overlay(old, r, 61, 21);
      break;
    default:
      throw std::runtime_error{"unexpected mission merge table"};
    }
  }

  auto text_ref(int16_t id) const->int16_t {
    if(id == -1) return -1;
    int16_t index{0};
    for(auto const &[key, value] : strings) {
      if(key == -1) continue;
      if(key == id) return index;
      ++index;
    }
    return -1;
  }

  void read_text(bytes data) {
    if(data.empty()) return;
    binary_reader file{data, "mission language text"};
    auto const count{file.integer<uint16_t>()};
    for(unsigned int i{0}; i < count; ++i) {
      auto const id{file.integer<int16_t>()};
      auto const condition{file.integer<int16_t>()};
      file.take(2);
      auto const bytes{file.take(file.integer<uint16_t>())};
      if(!gate(condition)) continue;
      auto const end{std::ranges::find(bytes, uint8_t{})};
      std::string text{bytes.begin(), end};
      auto const old{std::ranges::find_if(strings, [id](auto const &s){return id != -1 && s.first == id;})};
      if(old == strings.end()) {
        strings.emplace_back(id, std::move(text));
      } else {
        old->second = std::move(text);
      }
    }
    file.require_end();
  }

  auto text_package(size_t table)->std::optional<record> {
    std::optional<record> slot;
    bool survived{false};
    for(auto r : source.tables[table]) {
      if(!survived) slot = r;
      if(!gate(r[0])) continue;
      for(size_t i{1}; i < r.size() - 1; ++i) r[i] = text_ref(r[i]);
      if(r.back() != -1) {
        auto const index{ref(2, r.back())};
        if(index >= 0) r.back() = kept[2].at(index)[3];
      }
      if(!survived) slot = std::move(r);
      survived = true;
    }
    return slot;
  }

  auto text_lines() const->std::vector<std::string> {
    std::vector<std::string> out;
    for(auto const &[id, value] : strings) out.push_back(value);
    return out;
  }

  void values() {
    for(auto const &r : source.tables[2]) {
      if(gate(r[1])) merge(2, r);
    }
  }

  void process(size_t which, record r) {
    if(which == 7) {
      for(size_t i{5}; i < r.size(); ++i) remap(r, i, 5);
    }
    if(!gate(r[1])) return;
    bool const variant_row{which == 5 || which == 6 || which == 7 || (which >= 11 && which <= 14)};
    if(variant_row && r[2] != -1) {
      auto const &from{*variant(which, r[2])};
      if(which == 5) {
        copy(r, from, 5, 6);
      } else if(which == 6) {
        r[4] = from[4];
      } else if(which == 7) {
        r.resize(from.size());
        copy(r, from, 4, from.size() - 4);
      } else {
        size_t const skip{which == 11 ? 37u : which == 12 ? 27u : which == 13 ? 7u : r.size()};
        for(size_t i{4}; i < r.size(); ++i) {
          if(i != skip) r[i] = from[i];
        }
      }
    } else {
      switch(which) {
      case 8:
        remap(r, 4, 5);
        if(r[3] == 0) remap(r, 5, 5);
        break;
      case 9:
        for(size_t i{5}; i < 13; ++i) remap(r, i, 8);
        for(size_t i{34}; i < 39; ++i) r[i] = text_ref(r[i]);
        break;
      case 10:
        for(size_t i{3}; i < 15; ++i) {
          if(i != 4) remap(r, i, 9);
        }
        break;
      case 11:
        remap(r, 35, 5);
        remap(r, 36, 6);
        remap(r, 69, 9);
        remap(r, 70, 9);
        break;
      case 12:
        remap(r, 24, 5);
        remap(r, 25, 6);
        remap(r, 48, 9);
        remap(r, 49, 9);
        break;
      case 13:
        remap(r, 5, 5);
        remap(r, 6, 6);
        remap(r, 28, 9);
        remap(r, 29, 9);
        break;
      case 14:
        remap(r, 6, 5);
        remap(r, 7, 7);
        remap(r, 10, 9);
        r[9] = subject(r[8], r[9], false);
        break;
      case 15:
        remap(r, 25, 5);
        remap(r, 26, 6);
        remap(r, 27, 7);
        remap(r, 59, 9);
        for(size_t i{28}; i < 48; ++i) {
          if(r[23] >= 0 && r[23] <= 2) remap(r, i, 11 + r[23]);
        }
        for(size_t i{48}; i < 58; ++i) remap(r, i, 14);
        break;
      default:
        break;
      }
    }
    if(which == 5 && r[4]) {
      auto const a{reference(kept[5], r[5], false)};
      auto const b{reference(kept[5], r[7], false)};
      if(a < 0 || b < 0) throw std::runtime_error{"mission sum point has unresolved operands"};
      for(size_t at{5}; at < 11; at += 2) {
        auto const number{[at](record const &point){
          return static_cast<uint32_t>(static_cast<uint16_t>(point[at])) | (static_cast<uint32_t>(static_cast<uint16_t>(point[at + 1])) << 16);
        }};
        auto const sum{number(kept[5][a]) + number(kept[5][b])};
        r[at] = wrap_word(sum);
        r[at + 1] = wrap_word(sum >> 16);
      }
    }
    merge(which, std::move(r));
  }

  void deferred_and_objectives() {
    for(auto &r : kept[14]) {
      if(r[8] == 0) remap(r, 9, 15);
    }
    for(auto &r : kept[9]) {
      if(r[3] >= 7 && r[3] <= 10) remap(r, 40, r[3] == 10 ? 15 : r[3] + 4);
    }
    for(auto r : source.tables[16]) {
      if(!gate(r[0])) continue;
      remap(r, 5, 5);
      remap(r, 6, 7);
      r[7] = text_ref(r[7]);
      r[4] = subject(r[3], r[4]);
      kept[16].push_back(std::move(r));
    }
  }

  void export_rows(mission_script &script) const {
    for(size_t which{5}; which < 17; ++which) {
      for(auto const &r : kept[which]) {
        if(which != 16 && r[0] == -1) continue;
        record out;
        auto const words{[&](size_t first, size_t count){out.insert(out.end(), r.begin() + first, r.begin() + first + count);}};
        auto const pairs{[&](size_t first){
          for(size_t column{0}; column < 2; ++column) {
            for(size_t i{0}; i < 10; ++i) out.push_back(r[first + i * 2 + column]);
          }
        }};
        switch(which) {
        case 5:
          words(5, 6);
          break;
        case 6:
          words(4, 1);
          break;
        case 7:
          words(5, r[4]);
          break;
        case 8:
          words(3, 3);
          break;
        case 9:
          words(3, 10);
          pairs(14);
          words(34, 7);
          break;
        case 10:
          words(3, 12);
          break;
        case 11:
          words(4, 33);
          pairs(38);
          words(58, 14);
          break;
        case 12:
          words(4, 23);
          pairs(28);
          words(48, 3);
          break;
        case 13:
          words(4, 3);
          pairs(8);
          words(28, 3);
          break;
        case 14:
          words(4, 7);
          break;
        case 15:
          words(3, 57);
          pairs(61);
          words(81, 1);
          break;
        case 16:
          words(1, 7);
          pairs(9);
          break;
        }
        script.tables[which - 5].push_back(std::move(out));
      }
    }
  }

public:
  compiler(mission_source const &input, mission_compile_state &context) :
    source{input},
    state{context} {
    conditions();
  }

  auto compile(bytes text)->mission_compilation {
    mission_compilation result;
    result.script.header[0] = 1;
    for(auto const &patch : source.tables[1]) {
      if(!gate(patch[0])) continue;
      for(size_t i{0}; i < 10; ++i) {
        if(patch[i + 1] != (i == 0 ? 1 : 0)) result.script.header[i] = patch[i + 1];
      }
      for(size_t i{0}; i < 30; ++i) {
        if(patch[i + 11] != -1) state.clear_list[i] = patch[i + 11];
      }
    }
    for(auto index : state.clear_list) {
      if(index != -1) state.flags.at(static_cast<size_t>(index)) = 0;
    }
    read_text(text);
    values();
    result.text_package = text_package(3);
    for(size_t which{5}; which < 16; ++which) {
      for(auto const &r : source.tables[which]) process(which, r);
    }
    deferred_and_objectives();
    result.script.header[2] = 1;
    export_rows(result.script);
    if(result.text_package) {
      auto const &p{*result.text_package};
      auto const count{std::count_if(p.begin() + 1, p.begin() + 11, [](auto value){return value != -1;})};
      for(int i{0}; i < count; ++i) result.script.tables[12].push_back({p[1 + i]});
    }
    result.text = text_lines();
    result.conditions = kept[0];
    return result;
  }

  auto debrief(bytes text)->std::optional<mission_debrief> {
    read_text(text);
    values();
    auto const package{text_package(4)};
    if(!package) return std::nullopt;
    mission_debrief result;
    std::copy_n(package->begin() + 1, 30, result.lines.begin());
    result.movie = package->back();
    result.text = text_lines();
    return result;
  }
};

} // anonymous namespace

auto compile_mission(mission_source const &source, bytes text, mission_compile_state &state)->mission_compilation {
  return compiler{source, state}.compile(text);
}

auto compile_debrief(mission_source const &source, bytes text, mission_compile_state &state)->std::optional<mission_debrief> {
  return compiler{source, state}.debrief(text);
}

} // namespace earthsiege2

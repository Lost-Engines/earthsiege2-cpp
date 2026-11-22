#include "mission.h"
#include <bit>
#include <stdexcept>
#include "resources/binary_writer.h"
#include "resources/strings.h"

namespace earthsiege2 {
namespace {

std::array<int, 17> constexpr source_widths{7, 41, 4, 72, 32, 11, 5, -1, 6, 41, 15, 72, 51, 31, 11, 82, 29};
std::array<int, 13> constexpr script_widths{6, 1, -1, 3, 37, 12, 67, 46, 26, 7, 78, 27, 1};

auto words(binary_reader &file, size_t count)->mission_record {
  if(count > file.remaining() / 2) file.fail("truncated mission record");
  mission_record record;
  record.reserve(count);
  for(size_t i{0}; i < count; ++i) record.push_back(file.integer<int16_t>());
  return record;
}

void count(binary_writer &file, size_t value) {
  if(value > 32767) throw std::runtime_error{"mission table exceeds signed reference range"};
  file.integer(static_cast<uint16_t>(value));
}

} // anonymous namespace

auto read_mission_source(bytes data)->mission_source {
  binary_reader file{data, "mission source"};
  if(file.integer<int16_t>() != 5) file.fail("expected mission revision 5");
  mission_source source;
  for(size_t table{0}; table < source.tables.size(); ++table) {
    auto const records{file.integer<uint16_t>()};
    if(records > 10000) file.fail("excessive mission table count");
    for(unsigned int i{0}; i < records; ++i) {
      auto record{words(file, source_widths[table] < 0 ? 5 : source_widths[table])};
      if(table == 7) {
        if(record[4] < 0) file.fail("negative route length");
        auto const route{words(file, record[4])};
        record.insert(record.end(), route.begin(), route.end());
      }
      source.tables[table].push_back(std::move(record));
    }
  }
  file.require_end();
  return source;
}

auto read_mission_script(bytes data)->mission_script {
  binary_reader file{data, "compiled mission"};
  mission_script script;
  for(auto &value : script.header) value = file.integer<int16_t>();
  for(size_t table{0}; table < script.tables.size(); ++table) {
    auto const count{file.integer<uint16_t>()};
    if(count > 10000) file.fail("excessive compiled mission table count");
    for(unsigned int i{0}; i < count; ++i) {
      auto const length{script_widths[table] < 0 ? file.integer<uint16_t>() : script_widths[table]};
      script.tables[table].push_back(words(file, length));
    }
  }
  auto const tail{file.take(file.remaining())};
  script.trailing_data.assign(tail.begin(), tail.end());
  return script;
}

auto write_mission_script(mission_script const &script)->std::vector<uint8_t> {
  binary_writer file;
  for(auto const value : script.header) file.integer(value);
  for(size_t table{0}; table < script.tables.size(); ++table) {
    count(file, script.tables[table].size());
    for(auto const &record : script.tables[table]) {
      if(script_widths[table] < 0) {
        count(file, record.size());
      } else if(record.size() != static_cast<size_t>(script_widths[table])) throw std::runtime_error{"wrong compiled mission record width"};
      for(auto const value : record) file.integer(value);
    }
  }
  file.append(script.trailing_data);
  return file.take();
}

auto read_mission_text(bytes data)->std::vector<std::string> {
  // VSHELL opens MISSION.STR without truncation. A shorter mission can leave
  // the previous text after the length-prefixed resource read by DBSIM.
  binary_reader file{data, "compiled mission text"};
  auto extent = file.integer<uint32_t>();
  file.take(extent);
  auto groups = read_string_groups(data.first(file.position()));
  if(groups.size() != 1) throw std::runtime_error{"compiled mission text requires one group"};
  std::vector<std::string> result;
  for(auto &line : groups[0]) result.push_back(std::move(line.text));
  return result;
}

auto write_mission_text(std::vector<std::string> const &strings)->std::vector<uint8_t> {
  binary_writer body;
  count(body, strings.size());
  for(auto const &text : strings) {
    count(body, text.size() + 1);
    body.string(text);
    body.integer(uint8_t{});
  }
  auto const payload{body.take()};
  binary_writer file;
  file.integer(static_cast<uint32_t>(payload.size()));
  file.append(payload);
  return file.take();
}

auto mission_script::table(mission_block block) const->mission_table const & {
  return tables.at(static_cast<size_t>(block));
}

auto mission_script::point(size_t index) const->vec3<int32_t> {
  auto const &record{table(mission_block::points).at(index)};
  vec3<int32_t> point{};
  for(size_t i{0}; i < 3; ++i) {
    auto const value{static_cast<uint32_t>(static_cast<uint16_t>(record.at(i * 2))) | (static_cast<uint32_t>(static_cast<uint16_t>(record.at(i * 2 + 1))) << 16)};
    point[i] = std::bit_cast<int32_t>(value);
  }
  return point;
}

} // namespace earthsiege2

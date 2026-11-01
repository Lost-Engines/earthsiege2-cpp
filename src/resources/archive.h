#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "resources/binary_reader.h"

namespace earthsiege2 {

struct archive_entry {
  std::string name;
  uint32_t offset{};
  uint32_t size{};
  uint32_t timestamp{};
};

class archive {
private:
  std::vector<uint8_t> data;
  uint32_t program_mask{};
  uint8_t precedence{};
  std::map<std::string, archive_entry, std::less<>> catalogue;

public:
  explicit archive(std::filesystem::path const &path);
  explicit archive(std::vector<uint8_t> data, std::string label);
  auto programs() const->uint32_t;
  auto priority() const->uint8_t;
  auto entries() const->std::map<std::string, archive_entry, std::less<>> const &;
  auto find(std::string_view name) const->archive_entry const *;
  auto read(archive_entry const &entry) const->bytes;
};

} // namespace earthsiege2

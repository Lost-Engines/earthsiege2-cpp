#pragma once
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "resources/archive.h"

namespace earthsiege2 {

enum class program : uint32_t {
  simulator = 1,
  shell = 0x100
};

struct resource_reference {
  archive const *volume{nullptr};
  archive_entry const *entry{nullptr};
  std::string archive_name;
};

class resource_store {
private:
  std::vector<std::unique_ptr<archive>> volumes;
  std::map<std::string, std::filesystem::path, std::less<>> loose_files;
  std::map<std::string, resource_reference, std::less<>> simulator;
  std::map<std::string, resource_reference, std::less<>> shell;

public:
  explicit resource_store(std::filesystem::path const &root);
  auto loose_file(std::string_view name) const->std::filesystem::path;
  auto entries(program target) const->std::map<std::string, resource_reference, std::less<>> const &;
  auto find(std::string_view name, program target = program::simulator) const->resource_reference const *;
  auto read(std::string_view name, program target = program::simulator) const->bytes;
};

} // namespace earthsiege2

#pragma once

#include <filesystem>

namespace earthsiege2 {

auto executable_directory()->std::filesystem::path;
auto user_save_directory()->std::filesystem::path;
bool open_manual(std::filesystem::path const &path);

} // namespace earthsiege2

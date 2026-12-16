#include "paths.h"
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <spawn.h>
#include <sys/wait.h>
#elif defined(__unix__)
#include <spawn.h>
#include <sys/wait.h>
#endif // _WIN32
#if !defined(_WIN32)
extern char **environ;
#endif // !defined(_WIN32)

namespace earthsiege2 {

auto executable_directory()->std::filesystem::path {
  std::error_code error;
#ifdef _WIN32
  std::wstring name(32768, L'\0');
  auto length = GetModuleFileNameW(nullptr, name.data(), DWORD(name.size()));
  if(!length || length >= name.size()) return {};
  name.resize(length);
#elif defined(__APPLE__)
  uint32_t length = 0;
  _NSGetExecutablePath(nullptr, &length);
  std::string name(length, '\0');
  if(_NSGetExecutablePath(name.data(), &length) != 0) return {};
  name.resize(name.size() - 1);
#elif defined(__linux__)
  auto name = std::filesystem::read_symlink("/proc/self/exe", error);
  if(error) return {};
#else
  std::filesystem::path name;
  return {};
#endif
  return std::filesystem::canonical(name, error).parent_path();
}

auto user_save_directory()->std::filesystem::path {
  std::filesystem::path base;
#ifdef _WIN32
  if(auto const *value{_wgetenv(L"APPDATA")}; value && *value) base = value;
#else
  if(auto const *home{std::getenv("HOME")}; home && *home) {
#ifdef __APPLE__
    base = std::filesystem::path{home} / "Library/Application Support";
#else
    base = std::filesystem::path{home} / ".local/share";
#endif // __APPLE__
  }
#ifndef __APPLE__
  if(auto const *xdg{std::getenv("XDG_DATA_HOME")}; xdg && std::filesystem::path{xdg}.is_absolute()) base = xdg;
#endif // __APPLE__
#endif // _WIN32
  if(base.empty()) throw std::runtime_error{"cannot locate user data directory; use --save-dir"};
  auto const result{base / "lost-engines/earthsiege2"};
  std::filesystem::create_directories(result);
  return result;
}

bool open_manual(std::filesystem::path const &path) {
  auto const absolute{std::filesystem::absolute(path)};
#ifdef _WIN32
  return reinterpret_cast<intptr_t>(ShellExecuteW(nullptr, L"open", absolute.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
#else
#ifdef __APPLE__
  std::string command{"open"};
#else
  std::string command{"xdg-open"};
#endif // __APPLE__
  auto name{absolute.string()};
  char *arguments[]{command.data(), name.data(), nullptr};
  pid_t process{};
  if(posix_spawnp(&process, command.c_str(), nullptr, nullptr, arguments, environ)) return false;
  int status{0};
  pid_t waited{};
  do {
    waited = waitpid(process, &status, 0);
  } while(waited < 0 && errno == EINTR);
  return waited == process && WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif // _WIN32
}
} // namespace earthsiege2

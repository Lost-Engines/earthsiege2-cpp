#pragma once
#include <span>
#include <string>
#include <vector>
namespace earthsiege2 {
struct training_text {
  std::vector<std::string> lines;
  int widest{-1};
};
auto wrap_training_text(std::span<std::string const> sentences, int limit = 80) -> training_text;
} // namespace earthsiege2

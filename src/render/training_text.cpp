#include "training_text.h"
namespace earthsiege2 {
auto wrap_training_text(std::span<std::string const> sentences, int limit)->training_text {
  training_text result{{""}, -1};
  int line{0};
  int column{0};
  int count{0};
  int widest{0};
  for(auto const &text : sentences) {
    int length = int(text.size());
    if(length + column < limit) {
      if(!result.lines[line].empty()) {
        result.lines[line] += ' ';
      } else {
        ++count;
      }
      result.lines[line] += text;
      column += length + 1;
    } else {
      int split{-1};
      for(int k{0}; k < length; ++k) {
        bool last = k == length - 1;
        if(text[k] != ' ' && !last) {
          continue;
        }
        if(k + column < limit && !last) {
          split = k;
          continue;
        }
        std::string rest = text;
        int head{0};
        if(split >= 0) {
          result.lines[line] += ' ';
          result.lines[line] += text.substr(0, split);
          if(column == 0) {
            ++count;
          }
          head = split;
          column += split;
          if(column > widest) {
            --column;
            widest = column;
            result.widest = line;
          }
          rest = text.substr(split + 1);
        }
        ++line;
        result.lines.push_back(std::move(rest));
        column = length - head;
        ++count;
        break;
      }
    }
    if(column > widest) {
      widest = column - 1;
      result.widest = line;
    }
  }
  result.lines.resize(count);
  if(result.widest >= count) {
    result.widest = -1;
  }
  return result;
}
} // namespace earthsiege2

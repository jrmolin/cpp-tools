#include "cpptools/string_utils.h"

#include <cctype>

namespace cpptools {
namespace {

bool is_space(char value) {
  return std::isspace(static_cast<unsigned char>(value)) != 0;
}

}  // namespace

std::string trim(std::string_view text) {
  std::size_t begin = 0;
  while (begin < text.size() && is_space(text[begin])) {
    ++begin;
  }

  std::size_t end = text.size();
  while (end > begin && is_space(text[end - 1])) {
    --end;
  }

  return std::string(text.substr(begin, end - begin));
}

std::string to_lower(std::string_view text) {
  std::string lowered;
  lowered.reserve(text.size());

  for (char value : text) {
    lowered.push_back(
        static_cast<char>(std::tolower(static_cast<unsigned char>(value))));
  }

  return lowered;
}

std::vector<std::string> split(std::string_view text,
                               char delimiter,
                               SplitOptions options) {
  std::vector<std::string> parts;
  std::size_t start = 0;

  while (start <= text.size()) {
    const std::size_t end = text.find(delimiter, start);
    const std::string_view piece =
        end == std::string_view::npos
            ? text.substr(start)
            : text.substr(start, end - start);

    std::string part = options.trim_parts ? trim(piece) : std::string(piece);
    if (!options.skip_empty || !part.empty()) {
      parts.push_back(std::move(part));
    }

    if (end == std::string_view::npos) {
      break;
    }
    start = end + 1;
  }

  return parts;
}

std::string join(const std::vector<std::string>& parts,
                 std::string_view delimiter) {
  std::string result;

  // loop through parts and calculate the size of the output string, to minimize allocations
  std::size_t length = 0;
  for (auto &val : parts) {
    length += val.size() + delimiter.size();
  }

  if (length > 0) {
    result.reserve(length);
  }

  for (std::size_t index = 0; index < parts.size(); ++index) {
    if (index != 0) {
      result.append(delimiter);
    }
    result.append(parts[index]);
  }

  return result;
}

}  // namespace cpptools

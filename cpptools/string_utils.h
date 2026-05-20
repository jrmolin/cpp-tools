#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace cpptools {

struct SplitOptions {
  bool skip_empty = false;
  bool trim_parts = false;
};

std::string trim(std::string_view text);
std::string to_lower(std::string_view text);
std::vector<std::string> split(std::string_view text,
                               char delimiter,
                               SplitOptions options = {});
std::string join(const std::vector<std::string>& parts,
                 std::string_view delimiter);

}  // namespace cpptools

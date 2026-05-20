#include "cpptools/string_utils.h"

#include <iostream>
#include <string>

int main(int argc, char** argv) {
  std::string input;
  for (int index = 1; index < argc; ++index) {
    if (!input.empty()) {
      input.push_back(' ');
    }
    input.append(argv[index]);
  }

  if (input.empty()) {
    std::cerr << "usage: bazelisk run //drivers:text_tool -- <text>\n";
    return 2;
  }

  cpptools::SplitOptions options;
  options.skip_empty = true;
  options.trim_parts = true;

  const std::string cleaned = cpptools::trim(input);
  const std::vector<std::string> words = cpptools::split(cleaned, ' ', options);

  std::cout << "trimmed: " << cleaned << '\n';
  std::cout << "lower: " << cpptools::to_lower(cleaned) << '\n';
  std::cout << "words: " << cpptools::join(words, " | ") << '\n';

  return 0;
}

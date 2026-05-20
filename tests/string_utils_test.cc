#include "cpptools/string_utils.h"

#include <initializer_list>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

template <typename Actual, typename Expected>
void expect_eq(const Actual& actual, const Expected& expected, const char* name) {
  if (!(actual == expected)) {
    std::cerr << "FAIL " << name << ": expected " << expected << ", got "
              << actual << '\n';
    ++failures;
  }
}

void expect_words(const std::vector<std::string>& actual,
                  std::initializer_list<std::string> expected,
                  const char* name) {
  const std::vector<std::string> expected_words(expected);
  if (actual == expected_words) {
    return;
  }

  std::cerr << "FAIL " << name << ": expected " << expected_words.size()
            << " words, got " << actual.size() << '\n';
  ++failures;
}

}  // namespace

int main() {
  expect_eq(cpptools::trim("  hello bazel \n"), "hello bazel",
            "trim removes outer whitespace");
  expect_eq(cpptools::to_lower("AbC123"), "abc123",
            "to_lower converts letters");

  cpptools::SplitOptions options;
  options.skip_empty = true;
  options.trim_parts = true;

  expect_words(cpptools::split(" alpha, beta,,gamma ", ',', options),
               {"alpha", "beta", "gamma"}, "split trims and skips empty parts");

  const std::vector<std::string> path = {"one", "two", "three"};
  expect_eq(cpptools::join(path, "/"), "one/two/three",
            "join inserts delimiters");

  return failures == 0 ? 0 : 1;
}

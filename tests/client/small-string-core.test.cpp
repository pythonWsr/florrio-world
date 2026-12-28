#include "core/small_string.hpp"

#include <array>
#include <cassert>
#include <string_view>
#include <type_traits>
#include <utility>

using florr::client::core::SmallStringValue;
using florr::client::core::compare_small_string;
using namespace std::string_view_literals;

namespace {

static_assert(std::is_same_v<SmallStringValue, std::string>);

void comparison_uses_string_values() {
  struct Case {
    std::string_view left;
    std::string_view right;
    int order;
  };
  const std::array cases{
      Case{{}, {}, 0},
      Case{{}, "abc", -1},
      Case{"abc", {}, 1},
      Case{"abc", "abc", 0},
      Case{"abc", "abd", -1},
      Case{"abcd", "abc", 1},
      Case{"a\0b"sv, "a\0c"sv, -1},
      Case{"a\0b"sv, "a"sv, 1},
      Case{"\x7f"sv, "\x80"sv, -1},
      Case{"\xff"sv, "\0"sv, 1},
  };
  for (const auto& [left, right, expected] : cases) {
    const auto result = compare_small_string(left, right);
    assert((result > 0) - (result < 0) == expected);
  }
}

void ownership_and_mutation_use_standard_strings() {
  SmallStringValue value("a\0b", 3);
  value.append("c\0d", 3);
  assert(value == "a\0bc\0d"sv);
  value.reserve(4096);
  const auto bytes = value;
  assert(value == bytes);
  value.append(value);
  assert(value == "a\0bc\0da\0bc\0d"sv);
  value.assign(value, 2, 5);
  assert(value == "bc\0da"sv);
  value.push_back('\0');
  value.push_back('!');
  assert(value == "bc\0da\0!"sv);

  SmallStringValue moved(std::move(value));
  assert(moved == "bc\0da\0!"sv);
  value.assign("reused");
  assert(value == "reused");
  moved.clear();
  assert(moved.empty());
}

}  // namespace

int main() {
  comparison_uses_string_values();
  ownership_and_mutation_use_standard_strings();
}

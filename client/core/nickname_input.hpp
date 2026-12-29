#pragma once

#include <string>
#include <string_view>

namespace florr::client::core {

struct NicknameInputValue {
  std::string value;
  bool rewrite_native_value{};
};

// Browser UTF-8 is well formed. The native boundary consumes a C string.
[[nodiscard]] NicknameInputValue bound_nickname_input(
    std::string_view browser_utf8);

}  // namespace florr::client::core

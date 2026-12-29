#include "core/nickname_input.hpp"

#include "core/nickname_validation.hpp"

namespace florr::client::core {

NicknameInputValue bound_nickname_input(std::string_view browser_utf8) {
  const auto value = browser_utf8.substr(0, browser_utf8.find('\0'));
  if (value.size() <= nickname_maximum_bytes)
    return {std::string{value}, false};

  auto end = nickname_maximum_bytes;
  while (end != 0 &&
         (static_cast<unsigned char>(value[end]) & 0xc0u) == 0x80u)
    --end;
  return {std::string{value.substr(0, end)}, true};
}

}  // namespace florr::client::core

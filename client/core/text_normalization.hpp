#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace florr::client::core {

enum class TextNormalizationError : std::int32_t {
  none = 0,
  out_of_memory = -1,
  overflow = -2,
  invalid_utf8 = -3,
  unassigned = -4,
  invalid_options = -5,
};

struct NormalizedText {
  std::string text;
  TextNormalizationError error{};

  [[nodiscard]] bool ok() const noexcept {
    return error == TextNormalizationError::none;
  }
};

// Unicode 11 compatibility composition, case folding, punctuation lumping,
// default-ignorable removal and mark stripping. Input is length-delimited UTF-8,
// including embedded NUL bytes. Invalid UTF-8 returns no partial text.
[[nodiscard]] NormalizedText normalize_client_text(std::string_view input);

}  // namespace florr::client::core

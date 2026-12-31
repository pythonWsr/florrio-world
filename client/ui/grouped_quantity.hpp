#pragma once

#include "core/localization.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace florr::client::ui {

// A runtime-owned formatter shared by badge and other compact-number labels.
class GroupedQuantityFormatter {
 public:
  explicit GroupedQuantityFormatter(const core::LocalizationCatalog& catalog)
      : catalog_(catalog) {}

  // Capacity includes the terminating NUL used by callers. Zero/one capacity,
  // or two capacity with a negative value, does not initialize the locale cache.
  // The returned bytes can contain NUL and can end inside a UTF-8 sequence.
  [[nodiscard]] std::string format(
      double quantity, std::uint32_t capacity = 64,
      const core::TranslationContext& context = {});

 private:
  const core::LocalizationCatalog& catalog_;
  std::optional<std::uint64_t> grouping_;
  std::uint64_t squared_grouping_{};
  std::uint64_t cubed_grouping_{};
};

}  // namespace florr::client::ui

#pragma once

#include "core/localization.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace florr::client::ui {

// Shared by card and tooltip owners for the lifetime of the client runtime.
class TooltipQuantityFormatter {
 public:
  explicit TooltipQuantityFormatter(const core::LocalizationCatalog& catalog)
      : catalog_(catalog) {}

  // Retains up to 31 translated bytes, including embedded NUL bytes. Consumers
  // using C-string text see only the prefix before the first NUL.
  [[nodiscard]] std::string format(
      std::int32_t quantity, const core::TranslationContext& context = {});

 private:
  const core::LocalizationCatalog& catalog_;
  std::optional<std::int32_t> grouping_;
  std::int32_t squared_grouping_{};
};

}  // namespace florr::client::ui

#pragma once

#include "core/localization.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace florr::client::ui {

[[nodiscard]] std::string inventory_type_sort_key(
    const core::LocalizationCatalog& catalog, std::uint8_t type);

[[nodiscard]] bool inventory_sort_key_less(
    std::string_view first, std::string_view second) noexcept;

class InventoryTypeOrder {
 public:
  [[nodiscard]] std::span<const std::uint8_t> types(
      const core::LocalizationCatalog& catalog);
  void invalidate() noexcept { dirty_ = true; }
  [[nodiscard]] bool dirty() const noexcept { return dirty_; }

 private:
  bool dirty_{true};
  std::array<std::uint8_t, 118> types_{};
};

}  // namespace florr::client::ui

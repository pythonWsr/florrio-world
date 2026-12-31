#include "ui/inventory_type_order.hpp"

#include "core/text_normalization.hpp"

#include <algorithm>
#include <numeric>

namespace florr::client::ui {

std::string inventory_type_sort_key(
    const core::LocalizationCatalog& catalog, std::uint8_t type) {
  using Entity = net::TranslationEntity;
  const std::array<net::TranslationArgument, 1> arguments{
      Entity{Entity::Kind::petal, type, 0}};
  return core::normalize_client_text(
      catalog.translate("UI/Petal/SortName", arguments).text).text;
}

bool inventory_sort_key_less(
    std::string_view first, std::string_view second) noexcept {
  return std::lexicographical_compare(
      first.begin(), first.end(), second.begin(), second.end(),
      [](unsigned char left, unsigned char right) { return left < right; });
}

std::span<const std::uint8_t> InventoryTypeOrder::types(
    const core::LocalizationCatalog& catalog) {
  if (!dirty_) return types_;
  dirty_ = false;
  std::iota(types_.begin(), types_.end(), std::uint8_t{1});
  // These localized names are immutable for the client instance. Compute each
  // key once per rebuild instead of translating it on every comparison.
  std::array<std::string, 119> keys;
  for (const auto type : types_) keys[type] = inventory_type_sort_key(catalog, type);
  std::stable_sort(types_.begin(), types_.end(),
      [&](std::uint8_t first, std::uint8_t second) {
        return inventory_sort_key_less(keys[first], keys[second]);
      });
  return types_;
}

}  // namespace florr::client::ui

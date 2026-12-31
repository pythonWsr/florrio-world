#include "ui/inventory_search.hpp"

#include "core/text_normalization.hpp"

#include <algorithm>

namespace florr::client::ui {

std::string normalize_inventory_search_text(std::string_view text) {
  auto normalized = core::normalize_client_text(text).text;
  std::erase_if(normalized, [](char byte) {
    return byte == '\t' || byte == '\n' || byte == '\f' ||
           byte == '\r' || byte == ' ';
  });
  return normalized;
}

void InventorySearch::set_query(std::string_view text) {
  query_ = normalize_inventory_search_text(text);
}

std::string_view InventorySearch::search_text(
    net::TypeRarity descriptor, const core::LocalizationCatalog& catalog) {
  if (descriptor.type >= texts_.size() ||
      descriptor.rarity >= texts_.front().size()) return {};
  auto& cached = texts_[descriptor.type][descriptor.rarity];
  if (!cached.empty()) return cached;
  const std::array<net::TranslationArgument, 1> arguments{
      net::TranslationEntity{net::TranslationEntity::Kind::petal,
                             descriptor.type, descriptor.rarity}};
  auto text = catalog.translate("UI/Petal/Name", arguments).text;
  text += '\0';
  text += catalog.translate("UI/Petal/FullName", arguments).text;
  text += '\0';
  text += catalog.translate("UI/Petal/SortName", arguments).text;
  cached = normalize_inventory_search_text(text);
  return cached;
}

bool InventorySearch::matches(
    net::TypeRarity descriptor, const core::LocalizationCatalog& catalog) {
  if (query_.empty()) return true;
  return search_text(descriptor, catalog).find(query_) != std::string_view::npos;
}

}  // namespace florr::client::ui

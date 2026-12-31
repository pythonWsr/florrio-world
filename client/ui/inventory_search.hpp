#pragma once

#include "core/localization.hpp"
#include "net/packet_reader.hpp"

#include <array>
#include <string>
#include <string_view>

namespace florr::client::ui {

[[nodiscard]] std::string normalize_inventory_search_text(std::string_view text);

class InventorySearch {
 public:
  void set_query(std::string_view text);
  [[nodiscard]] std::string_view query() const noexcept { return query_; }
  [[nodiscard]] bool matches(net::TypeRarity descriptor,
                             const core::LocalizationCatalog& catalog);

  // The original per-descriptor text survives query and view changes. Empty
  // texts remain eligible for rebuilding; there is no separate ready flag.
  [[nodiscard]] std::string_view search_text(
      net::TypeRarity descriptor, const core::LocalizationCatalog& catalog);

 private:
  std::string query_;
  std::array<std::array<std::string, 10>, 119> texts_;
};

}  // namespace florr::client::ui

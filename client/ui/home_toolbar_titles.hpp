#pragma once

#include "core/localization.hpp"

#include <array>
#include <cstddef>
#include <optional>

namespace florr::client::ui {

using CraftToolbarTitleProvider = core::TranslationResult (*)(
    void* context, const core::LocalizationCatalog& catalog,
    const core::TranslationContext& translation);

struct CraftToolbarTitleStrategy {
  void* context{};
  CraftToolbarTitleProvider provider{};
  bool dirty{true};
  core::TranslationResult cached{};
};

core::TranslationResult initial_craft_toolbar_title(
    void* context, const core::LocalizationCatalog& catalog,
    const core::TranslationContext& translation);

CraftToolbarTitleStrategy initial_craft_toolbar_title_strategy() noexcept;

const core::TranslationResult& resolve_craft_toolbar_title(
    CraftToolbarTitleStrategy& strategy,
    const core::LocalizationCatalog& catalog,
    const core::TranslationContext& translation = {});

class HomeToolbarTitles {
 public:
  // These are translated source strings, not the f625 text document.
  const core::TranslationResult* resolve(
      std::size_t slot, const core::LocalizationCatalog& catalog,
      CraftToolbarTitleStrategy& craft,
      const core::TranslationContext& translation = {});

  // Ordinary providers are lazy once, even if the catalog or locale changes.
  // Reset represents rebuilding their owning client state.
  void reset() noexcept;

 private:
  std::array<std::optional<core::TranslationResult>, 12> fixed_{};
};

}  // namespace florr::client::ui

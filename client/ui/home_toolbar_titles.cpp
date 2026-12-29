#include "ui/home_toolbar_titles.hpp"

#include "ui/home_toolbar.hpp"

namespace florr::client::ui {

core::TranslationResult initial_craft_toolbar_title(
    void*, const core::LocalizationCatalog& catalog,
    const core::TranslationContext& translation) {
  return catalog.translate("UI/Craft/Title", {}, translation);
}

CraftToolbarTitleStrategy initial_craft_toolbar_title_strategy() noexcept {
  return {.provider = initial_craft_toolbar_title};
}

const core::TranslationResult& resolve_craft_toolbar_title(
    CraftToolbarTitleStrategy& strategy,
    const core::LocalizationCatalog& catalog,
    const core::TranslationContext& translation) {
  if (strategy.dirty) {
    strategy.dirty = false;
    if (strategy.provider) {
      strategy.cached =
          strategy.provider(strategy.context, catalog, translation);
    } else {
      strategy.cached = {.text = {},
                         .error = core::TranslationError::invalid_argument,
                         .errors = 1};
    }
  }
  return strategy.cached;
}

const core::TranslationResult* HomeToolbarTitles::resolve(
    std::size_t slot, const core::LocalizationCatalog& catalog,
    CraftToolbarTitleStrategy& craft,
    const core::TranslationContext& translation) {
  const auto descriptors = home_toolbar_descriptors();
  if (slot >= descriptors.size()) return nullptr;
  if (descriptors[slot].dynamic_title) {
    return &resolve_craft_toolbar_title(craft, catalog, translation);
  }
  auto& cached = fixed_[slot];
  if (!cached) {
    cached = catalog.translate(descriptors[slot].title_key, {}, translation);
  }
  return &*cached;
}

void HomeToolbarTitles::reset() noexcept {
  for (auto& cached : fixed_) cached.reset();
}

}  // namespace florr::client::ui

#pragma once

#include "core/localization.hpp"
#include "input/rectangle.hpp"
#include "render/text_measurement.hpp"

#include <cstdint>
#include <optional>

namespace florr::client::ui {

// Called inside the title's dirty branch, after its localized text is updated.
// Returns whether any font change invalidated the separately owned draw cache.
[[nodiscard]] bool fit_petal_card_title(render::MeasuredText& text,
                                        render::TextMeasurer& measurer,
                                        float side, float outline_ratio) noexcept;

struct PetalCardTitleFrame {
  std::uint8_t type{};
  std::uint8_t rarity{};
  bool show_title{};
  float side{};
  float outline_ratio{};
  input::Affine parent{1, 0, 0, 1, 0, 0};
};

struct PetalCardTitlePlacement {
  input::Point origin{};
  input::Affine transform{};
};

struct PetalCardTitlePreparation {
  bool draw_cache_invalidated{};
  std::optional<PetalCardTitlePlacement> placement;
};

// Dirty and both text caches retain independent ownership in the card renderer.
// A hidden title leaves them untouched. Placement stops at the text draw call.
[[nodiscard]] PetalCardTitlePreparation prepare_petal_card_title(
    render::MeasuredText& text, bool& dirty, core::LocalizationCatalog& catalog,
    render::TextMeasurer& measurer, const PetalCardTitleFrame& frame,
    const core::TranslationContext& context = {});

}  // namespace florr::client::ui

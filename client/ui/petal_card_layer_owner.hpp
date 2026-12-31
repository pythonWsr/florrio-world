#pragma once

#include "ui/petal_card_background.hpp"
#include "ui/petal_card_badge_renderer.hpp"
#include "ui/petal_card_quantity_renderer.hpp"
#include "ui/petal_card_title_renderer.hpp"

namespace florr::client::ui {

// A live petal or tooltip renderer remains an explicit owner. The callback
// borrows the shared semantic drawing state and must retain its Canvas cache
// fields when issuing commands. It returns whether it emitted a layer.
using PetalCardLayerCallback = bool (*)(void* user,
                                        render::CanvasCommands& commands,
                                        PetalCard& card,
                                        PetalCardBackgroundPaint& paint,
                                        double delta_ms) noexcept;

struct PetalCardOptionalLayer {
  void* user{};
  PetalCardLayerCallback draw{};
};

struct PetalCardLayerDependencies {
  core::LocalizationCatalog* catalog{};
  render::TextMeasurer* measurer{};
  TooltipQuantityFormatter* quantity_formatter{};
  GroupedQuantityFormatter* badge_formatter{};
  PetalCardTitlePaint* title_paint{};
  PetalCardQuantityPaint* quantity_paint{};
  PetalCardBadgePaint* badge_paint{};
  PetalCardOptionalLayer live_petal{};
  PetalCardOptionalLayer tooltip{};
};

struct PetalCardLayerDrawing {
  bool supported{true};
  bool background_visible{};
  bool live_petal_visible{};
  bool title_visible{};
  bool quantity_visible{};
  bool badge_visible{};
  bool tooltip_visible{};
  bool title_cache_invalidated{};
  bool quantity_cache_invalidated{};
  bool badge_cache_invalidated{};
  bool transformed{};
};

// Original f533 sequence after shared frame setup:
// background -> title-shifted normalized live petal -> centered frame -> title
// -> badge -> quantity -> tooltip -> input frame. Missing dependencies are
// skipped, never replaced by placeholder geometry. The tooltip callback
// receives stepped tooltip_alpha. Composed-parent frames remain an explicit
// unsupported boundary, as do invalid rarity values, before commands or card
// state are mutated.
[[nodiscard]] PetalCardLayerDrawing render_petal_card_layers(
    render::CanvasCommands& commands, PetalCard& card,
    PetalCardBackgroundRenderer& backgrounds,
    PetalCardBackgroundPaint& background_paint,
    PetalCardLayerDependencies dependencies, bool direct_background,
    bool renderer_mode, double delta_ms,
    const core::TranslationContext& context = {});

}  // namespace florr::client::ui
